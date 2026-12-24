#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"
#include "celestia/frontend/semantic/collector/ScopeGuard.hpp"
#include "celestia/frontend/semantic/collector/SymbolCollectorDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/Scope.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"

#include "debug/Trace.hpp"

#include <stdexcept>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

SymbolCollector::SymbolCollector(SemanticContext &context) : context(context), hir_(*context.unit.hir) {
  if (!context.unit.hir) throw std::logic_error("SymbolCollector requires a valid HIR");
}

void SymbolCollector::collect() {
  for (const auto module_id : hir_.root_modules) {
    if (!module_id.is_valid()) throw std::logic_error("invalid root module ID in HIR");

    collect_declaration(module_id);
  }
}

void SymbolCollector::collect_generic_parameters(std::vector<hir::GenericParameter> &parameters) {
  for (auto &parameter : parameters) {
    parameter.symbol = declare_symbol(parameter.name.text, SymbolKind::GenericParameter, false, parameter.name.info.slice);

    if (parameter.symbol.is_valid()) { debug::Trace::log(debug::Category::SymbolCollector, "GenericParameter '{}' -> symbol {}", parameter.name.text, parameter.symbol.index()); }
  }
}

SymbolId SymbolCollector::declare_symbol(std::string_view name, SymbolKind kind, bool exported, SourceSlice slice) {

  if (name.empty()) throw std::logic_error("cannot declare a symbol with an empty name");

  const auto scope_id = context.stack.current();

  if (!scope_id.is_valid()) throw std::logic_error("cannot declare symbol without an active scope");

  const auto existing = ScopeLookup::find_local(context.get_env(), scope_id, name);

  if (existing.is_valid()) {
    collector::diagnostics::report_redeclaration(context, existing, slice);
    return SymbolId::invalid();
  }

  const auto symbol_id = context.get_env().symbols.create_symbol(
      std::string(name), kind, exported, core::source::SourceLocation{slice, &context.unit.source});

  if (!symbol_id.is_valid()) throw std::logic_error("failed to create symbol");

  auto &scope = context.get_env().scopes.get(scope_id);

  const bool inserted = scope.symbols.insert(std::string(name), symbol_id);

  if (!inserted) throw std::logic_error("failed to insert symbol into scope");

  return symbol_id;
}

ScopeId SymbolCollector::enter_scope(core::ScopeKind kind) {
  const auto parent = context.stack.current();

  if (!parent.is_valid()) throw std::logic_error("cannot create scope without a valid parent scope");

  const auto scope = context.get_env().scopes.create_scope(kind, parent);

  if (!scope.is_valid()) throw std::logic_error("failed to create semantic scope");

  context.stack.push(scope);

  if (context.stack.current() != scope) throw std::logic_error("scope stack corrupted after push");

  return scope;
}


void SymbolCollector::collect_block(hir::BlockExpression &block) {
  const auto scope = enter_scope(core::ScopeKind::Block);

  ScopeGuard guard([this] { context.stack.pop(); });

  block.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Block (scope {})", scope.index());

  for (const auto &item : block.items) {
    std::visit(
        [this](auto id) {
          using T = decltype(id);

          if constexpr (std::is_same_v<T, hir::DeclId>)
            collect_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            collect_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            collect_expression(id);
        },
        item.value);
  }

  if (block.value.is_valid()) collect_expression(block.value);
}

void SymbolCollector::collect_statement(hir::StmtId id) {
  if (!id.is_valid()) throw std::logic_error("invalid statement ID in HIR");

  auto &statement = hir_.statements.get(id);

  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::ExpressionStatement>) {
          collect_expression(node.expression);
        } else if constexpr (std::is_same_v<T, hir::ReturnStatement>) {
          collect_expression(node.value);
        }
      },
      statement);
}

void SymbolCollector::collect_expression(hir::ExprId id) {
  // Expressions can be optional in the HIR.
  if (!id.is_valid()) return;

  auto &expression = hir_.expressions.get(id);

  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::BlockExpression>) {
          collect_block(node);

        } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
          collect_expression(node.lhs);
          collect_expression(node.rhs);

        } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
          collect_expression(node.operand);

        } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
          collect_expression(node.callee);

          for (const auto argument : node.arguments) collect_expression(argument);

        } else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
          collect_expression(node.target);
          collect_expression(node.value);

        } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
          collect_expression(node.base);

        } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
          collect_expression(node.base);
          collect_expression(node.index);

        } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
          collect_expression(node.condition);
          collect_expression(node.then_branch);
          collect_expression(node.else_branch);

        } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
          collect_expression(node.condition);
          collect_expression(node.body);

        } else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
          for (const auto element : node.elements) collect_expression(element);

        } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
          for (const auto &field : node.fields) {
            collect_expression(field.key);
            collect_expression(field.value);
          }

        } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
          for (const auto &field : node.fields) collect_expression(field.value);

        } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
          collect_expression(node.value);

          for (auto &arm : node.arms) {
            const auto scope = enter_scope(core::ScopeKind::Block);

            ScopeGuard guard([this] { context.stack.pop(); });

            arm.scope = scope;

            collect_pattern(arm.pattern, SymbolKind::Variable);
            collect_expression(arm.body);
          }
        }
      },
      expression);
}

} // namespace celestia::semantic