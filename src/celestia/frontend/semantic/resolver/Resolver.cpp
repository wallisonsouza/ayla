#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/frontend/semantic/resolver/ResolverDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"
#include "debug/Trace.hpp"

#include <cassert>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

Resolver::Resolver(SemanticContext &context) : context(context), hir_(*context.unit.hir), stack(ScopeId::invalid()) {}

void Resolver::resolve_root() {
  for (const auto module_id : hir_.root_modules) {
    if (module_id.is_valid()) resolve_declaration(module_id);
  }
}

SymbolId Resolver::require_symbol(const hir::Name &name, ScopeId scope_id) {
  if (name.text.empty() || !scope_id.is_valid()) return SymbolId::invalid();

  const auto symbol = ScopeLookup::lookup(context.get_env(), scope_id, name.text);
  if (symbol.is_valid()) {
    const auto &resolved = context.get_env().symbols.get(symbol);
    debug::Trace::log(debug::Category::Resolver, "Resolved '{}' -> symbol {} ({}) in scope {}", name.text, symbol.index(), resolved.name, scope_id.index());
  } else {
    resolver::diagnostics::report_undefined_symbol(context, name);

    debug::Trace::log(debug::Category::Resolver, "Unresolved '{}' in scope {}", name.text, scope_id.index());
  }
  return symbol;
}

void Resolver::set_owner(SymbolId symbol) {
  if (!symbol.is_valid() || !current_module.is_valid()) return;
  context.get_env().symbols.get(symbol).module = current_module;
}

void Resolver::resolve_module(hir::ModuleDeclaration &node) {
  if (!node.scope.is_valid()) return;

  const auto previous_module = current_module;
  current_module = node.module;

  stack.push(node.scope);
  debug::Trace::log(debug::Category::Resolver, "Module '{}' -> module {} (scope {})", node.name.text, node.module.index(), node.scope.index());

  for (const auto declaration : node.declarations) resolve_declaration(declaration);

  stack.pop();
  current_module = previous_module;
}

void Resolver::resolve_function(hir::FunctionDeclaration &node) {
  set_owner(node.symbol);
  debug::Trace::log(debug::Category::Resolver, "Function '{}' -> symbol {} (scope {})", node.name.text, node.symbol.index(), node.scope.index());
  if (!node.scope.is_valid()) return;

  stack.push(node.scope);

  for (auto &generic : node.generic_parameters) {
    set_owner(generic.symbol);
    for (const auto constraint : generic.constraints) resolve_type(constraint);
  }

  for (const auto parameter : node.parameters) resolve_pattern(parameter);
  resolve_type(node.return_type);
  resolve_expression(node.body);

  stack.pop();
}

void Resolver::resolve_block(hir::BlockExpression &node) {
  if (node.scope.is_valid()) stack.push(node.scope);

  for (const auto &item : node.items) {
    std::visit(
        [this](auto id) {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            resolve_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            resolve_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            resolve_expression(id);
        },
        item.value);
  }

  resolve_expression(node.value);
  if (node.scope.is_valid()) stack.pop();
}

void Resolver::resolve_declaration(hir::DeclId id) {
  if (!id.is_valid()) return;

  auto &declaration = hir_.declarations.get(id);
  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::ModuleDeclaration>) {
          resolve_module(node);
        } else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
          resolve_function(node);
        } else if constexpr (std::is_same_v<T, hir::VariableDeclaration>) {
          if (node.symbol.is_valid()) {
            set_owner(node.symbol);
            debug::Trace::log(debug::Category::Resolver, "Variable declaration -> symbol {}", node.symbol.index());
          }
          resolve_pattern(node.pattern);
          resolve_expression(node.initializer);
        } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
          set_owner(node.symbol);
          debug::Trace::log(debug::Category::Resolver, "Struct '{}' -> symbol {} (scope {})", node.name.text, node.symbol.index(), node.scope.index());
          if (node.scope.is_valid()) stack.push(node.scope);
          for (auto &generic : node.generic_parameters) {
            set_owner(generic.symbol);
            for (const auto constraint : generic.constraints) resolve_type(constraint);
          }
          for (auto &field : node.fields) {
            set_owner(field.symbol);
            resolve_type(field.type_expression);
          }
          for (const auto composition : node.compositions) resolve_type(composition);
          if (node.scope.is_valid()) stack.pop();
        } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
          set_owner(node.symbol);
          debug::Trace::log(debug::Category::Resolver, "Enum '{}' -> symbol {} (scope {})", node.name.text, node.symbol.index(), node.scope.index());
          if (node.scope.is_valid()) stack.push(node.scope);
          for (auto &generic : node.generic_parameters) {
            set_owner(generic.symbol);
            for (const auto constraint : generic.constraints) resolve_type(constraint);
          }
          for (auto &variant : node.variants) {
            set_owner(variant.symbol);
            for (const auto payload : variant.payload) resolve_type(payload);
          }
          if (node.scope.is_valid()) stack.pop();
        } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
          set_owner(node.symbol);
          if (node.scope.is_valid()) stack.push(node.scope);
          for (auto &generic : node.generic_parameters) {
            set_owner(generic.symbol);
            for (const auto constraint : generic.constraints) resolve_type(constraint);
          }
          for (const auto member : node.members) resolve_declaration(member);
          if (node.scope.is_valid()) stack.pop();
        } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
          if (node.scope.is_valid()) stack.push(node.scope);
          for (auto &generic : node.generic_parameters) {
            set_owner(generic.symbol);
            for (const auto constraint : generic.constraints) resolve_type(constraint);
          }
          resolve_type(node.target);
          resolve_type(node.capability);
          for (const auto member : node.members) resolve_declaration(member);
          if (node.scope.is_valid()) stack.pop();
        } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
          set_owner(node.symbol);
          if (node.scope.is_valid()) stack.push(node.scope);
          for (auto &generic : node.generic_parameters) {
            set_owner(generic.symbol);
            for (const auto constraint : generic.constraints) resolve_type(constraint);
          }
          if (node.scope.is_valid()) stack.pop();
        } else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>) {
          resolve_expression(node.body);
        } else if constexpr (std::is_same_v<T, hir::ImportDeclaration>) {
          // Import loading/module binding is handled by module discovery.
        }
      },
      declaration);
}

void Resolver::resolve_pattern(hir::PatternId id) {
  if (!id.is_valid()) return;

  auto &pattern = hir_.patterns.get(id);
  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          // NamedPattern introduces a declaration collected earlier. Preserve its
          // owner and report the binding without performing a name lookup.
          set_owner(node.symbol);
          if (node.symbol.is_valid()) {
            const auto &symbol = context.get_env().symbols.get(node.symbol);
            debug::Trace::log(debug::Category::Resolver, "Binding '{}' -> symbol {} ({}) in scope {}", node.name.text, node.symbol.index(), symbol.name, stack.current().index());
          }
          resolve_type(node.annotation);
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          node.symbol = require_symbol(node.name, stack.current());
          if (node.symbol.is_valid()) { debug::Trace::log(debug::Category::Resolver, "Enum variant pattern '{}' -> symbol {}", node.name.text, node.symbol.index()); }
          for (const auto argument : node.arguments) resolve_pattern(argument);
        }
      },
      pattern);
}

void Resolver::resolve_type(hir::TypeExprId id) {
  if (!id.is_valid()) return;

  auto &type = hir_.types.get(id);
  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::NamedType>) {
          node.symbol = require_symbol(node.name, stack.current());
          if (node.symbol.is_valid()) { debug::Trace::log(debug::Category::Resolver, "Type '{}' -> symbol {}", node.name.text, node.symbol.index()); }
        } else if constexpr (std::is_same_v<T, hir::GenericType>) {
          node.symbol = require_symbol(node.name, stack.current());
          if (node.symbol.is_valid()) { debug::Trace::log(debug::Category::Resolver, "Generic type '{}' -> symbol {}", node.name.text, node.symbol.index()); }
          for (const auto argument : node.arguments) resolve_type(argument);
        } else if constexpr (std::is_same_v<T, hir::FunctionType>) {
          for (const auto parameter : node.parameters) resolve_type(parameter);
          resolve_type(node.return_type);
        }
      },
      type);
}

void Resolver::resolve_statement(hir::StmtId id) {
  if (!id.is_valid()) return;

  auto &statement = hir_.statements.get(id);
  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
          resolve_expression(node.expression);
        else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
          resolve_expression(node.value);
      },
      statement);
}

void Resolver::resolve_expression(hir::ExprId id) {

  if (!id.is_valid()) return;

  auto &expression = hir_.expressions.get(id);

  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
          node.symbol = require_symbol(node.name, stack.current());
          if (node.symbol.is_valid()) { debug::Trace::log(debug::Category::Resolver, "Identifier '{}' -> symbol {}", node.name.text, node.symbol.index()); }
        } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
          resolve_expression(node.lhs);
          resolve_expression(node.rhs);
        } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
          resolve_expression(node.operand);
        } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
          resolve_expression(node.callee);
          for (const auto argument : node.generic_arguments) resolve_type(argument);
          for (const auto argument : node.arguments) resolve_expression(argument);
          if (node.callee.is_valid()) {
            auto &callee = hir_.expressions.get(node.callee);
            if (auto *identifier = std::get_if<hir::IdentifierExpression>(&callee))
              node.symbol = identifier->symbol;
            else if (auto *member = std::get_if<hir::MemberAccessExpression>(&callee))
              node.symbol = member->symbol;
          }
        } else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
          resolve_expression(node.target);
          resolve_expression(node.value);
        } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
          // The member itself is resolved after the base expression's type is known.
          resolve_expression(node.base);
        } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
          resolve_expression(node.base);
          resolve_expression(node.index);
        } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
          resolve_expression(node.condition);
          resolve_expression(node.then_branch);
          resolve_expression(node.else_branch);
        } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
          resolve_expression(node.condition);
          resolve_expression(node.body);
        } else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
          resolve_block(node);
        } else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
          for (const auto element : node.elements) resolve_expression(element);
        } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
          for (const auto &field : node.fields) resolve_expression(field.value);
        } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
          resolve_type(node.type_expression);
          for (const auto &field : node.fields) resolve_expression(field.value);
        } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
          resolve_expression(node.value);
          for (auto &arm : node.arms) {
            if (arm.scope.is_valid()) stack.push(arm.scope);
            resolve_pattern(arm.pattern);
            resolve_expression(arm.body);
            if (arm.scope.is_valid()) stack.pop();
          }
        }
      },
      expression);
}

} // namespace celestia::semantic
