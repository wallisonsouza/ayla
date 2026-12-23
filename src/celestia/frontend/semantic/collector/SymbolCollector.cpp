#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"

#include "celestia/frontend/semantic/collector/SymbolCollectorDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"
#include "debug/Trace.hpp"

#include <cassert>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

SymbolCollector::SymbolCollector(SemanticContext &context)
    : context(context), hir_(*context.unit.hir) {}

void SymbolCollector::collect() {
  for (const auto module_id : hir_.root_modules) {
    if (module_id.is_valid())
      collect_declaration(module_id);
  }
}

SymbolId SymbolCollector::declare_symbol(std::string_view name, SymbolKind kind,
                                         Visibility visibility, SourceSlice slice) {
  if (name.empty())
    return SymbolId::invalid();

  const auto scope_id = context.stack.current();
  assert(scope_id.is_valid());

  const auto existing = ScopeLookup::find_local(context.get_env(), scope_id, name);
  if (existing.is_valid()) {
    collector::diagnostics::report_redeclaration(context, existing, slice);
    return SymbolId::invalid();
  }

  const auto symbol_id = context.get_env().symbols.create_symbol(
      std::string(name), kind, visibility, false);
  assert(symbol_id.is_valid());

  auto &scope = context.get_env().scopes.get(scope_id);
  const bool inserted = scope.symbols.insert(std::string(name), symbol_id);
  assert(inserted);

  return symbol_id;
}

ScopeId SymbolCollector::enter_scope(core::ScopeKind kind) {
  const auto parent = context.stack.current();
  const auto scope = context.get_env().scopes.create_scope(kind, parent);
  if (scope.is_valid())
    context.stack.push(scope);
  return scope;
}

Visibility SymbolCollector::declaration_visibility(
    const std::vector<hir::Modifier> &modifiers) const {
  for (const auto modifier : modifiers) {
    if (modifier == hir::Modifier::Export)
      return Visibility::Public;
  }
  return Visibility::Private;
}

void SymbolCollector::collect_declaration(hir::DeclId id) {
  if (!id.is_valid())
    return;

  auto &declaration = hir_.declarations.get(id);
  std::visit([this](auto &node) {
    using T = std::decay_t<decltype(node)>;

    if constexpr (std::is_same_v<T, hir::ModuleDeclaration>)
      collect_module(node);
    else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>)
      collect_function(node);
    else if constexpr (std::is_same_v<T, hir::VariableDeclaration>)
      collect_variable(node);
    else if constexpr (std::is_same_v<T, hir::StructDeclaration>)
      collect_struct(node);
    else if constexpr (std::is_same_v<T, hir::EnumDeclaration>)
      collect_enum(node);
    else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>)
      collect_capability(node);
    else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>)
      collect_implementation(node);
    else if constexpr (std::is_same_v<T, hir::TypeDeclaration>)
      collect_type(node);
    else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>)
      collect_module_init(node);
    // Imports do not introduce a local symbol in the current language model.
  }, declaration);
}

void SymbolCollector::collect_module(hir::ModuleDeclaration &node) {
  if (node.name.text.empty())
    return;

  const auto module_id = context.get_env().modules.register_module(node.name.text);
  if (!module_id.is_valid())
    return;

  auto &module = context.get_env().modules.get(module_id);
  auto scope_id = module.scope_id();

  if (!scope_id.is_valid()) {
    const auto builtin_scope = context.get_env().modules
        .get(context.get_env().builtin_module).scope_id();
    scope_id = context.get_env().scopes.create_scope(core::ScopeKind::Module,
                                                      builtin_scope);
    if (!scope_id.is_valid())
      return;
    module.set_scope(scope_id);
  }

  node.module = module_id;
  node.scope = scope_id;

  context.stack.push(scope_id);
  debug::Trace::log(debug::Category::SymbolCollector,
                    "Module '{}' (scope {})", node.name.text, scope_id.index());

  for (const auto declaration_id : node.declarations)
    collect_declaration(declaration_id);

  context.stack.pop();
}

void SymbolCollector::collect_block(hir::BlockExpression &block) {
  // A function body uses its function scope. Nested block scopes can be
  // introduced explicitly once the language's block-scope rules require them.
  block.scope = context.stack.current();

  for (const auto &item : block.items) {
    std::visit([this](auto id) {
      using T = decltype(id);
      if constexpr (std::is_same_v<T, hir::DeclId>)
        collect_declaration(id);
      else if constexpr (std::is_same_v<T, hir::StmtId>)
        collect_statement(id);
      else if constexpr (std::is_same_v<T, hir::ExprId>)
        collect_expression(id);
    }, item.value);
  }

  if (block.value.is_valid())
    collect_expression(block.value);
}

void SymbolCollector::collect_statement(hir::StmtId id) {
  if (!id.is_valid())
    return;

  auto &statement = hir_.statements.get(id);
  std::visit([this](auto &node) {
    using T = std::decay_t<decltype(node)>;
    if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
      collect_expression(node.expression);
    else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
      collect_expression(node.value);
  }, statement);
}

void SymbolCollector::collect_expression(hir::ExprId id) {
  if (!id.is_valid())
    return;

  auto &expression = hir_.expressions.get(id);
  std::visit([this](auto &node) {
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
      for (const auto argument : node.arguments)
        collect_expression(argument);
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
      for (const auto element : node.elements)
        collect_expression(element);
    } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
      for (const auto &field : node.fields) {
        collect_expression(field.key);
        collect_expression(field.value);
      }
    } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
      for (const auto &field : node.fields)
        collect_expression(field.value);
    } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
      collect_expression(node.value);
      for (auto &arm : node.arms) {
        const auto scope = enter_scope(core::ScopeKind::Block);
        if (!scope.is_valid())
          continue;
        arm.scope = scope;
        collect_pattern(arm.pattern, SymbolKind::Variable);
        collect_expression(arm.body);
        context.stack.pop();
      }
    }
  }, expression);
}

} // namespace celestia::semantic
