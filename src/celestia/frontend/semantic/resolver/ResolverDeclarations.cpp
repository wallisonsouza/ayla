#include "celestia/frontend/semantic/resolver/Resolver.hpp"

#include <type_traits>
#include <variant>
#include "debug/Trace.hpp"

namespace celestia::semantic {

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

} // namespace celestia::semantic
