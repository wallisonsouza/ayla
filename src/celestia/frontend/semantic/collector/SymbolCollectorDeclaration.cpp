#include "celestia/core/modifiers/Modifier.hpp"
#include "celestia/frontend/semantic/collector/ScopeGuard.hpp"
#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"
#include "celestia/frontend/semantic/scope/Scope.hpp"
#include "debug/Trace.hpp"

namespace celestia::semantic {

void SymbolCollector::collect_declaration(hir::DeclId id) {
  if (!id.is_valid()) throw std::logic_error("invalid declaration ID in HIR");

  auto &declaration = hir_.declarations.get(id);

  std::visit(
      [this, id](auto &node) {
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
          collect_impl(node);
        else if constexpr (std::is_same_v<T, hir::TypeDeclaration>)
          collect_type(node);
        else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>)
          collect_expression(node.body);

        if constexpr (std::is_same_v<T, hir::FunctionDeclaration> || std::is_same_v<T, hir::StructDeclaration> || std::is_same_v<T, hir::EnumDeclaration> ||
                      std::is_same_v<T, hir::CapabilityDeclaration> || std::is_same_v<T, hir::TypeDeclaration>) {
          if (!node.symbol.is_valid()) hir_.mark_invalid(id);
        }
      },
      declaration);
}

void SymbolCollector::collect_module(hir::ModuleDeclaration &node) {
  if (node.name.text.empty()) { throw std::logic_error("module declaration has an empty name"); }

  auto &env = context.get_env();

  const auto module_id = env.modules.register_module(node.name.text);

  if (!module_id.is_valid()) { throw std::logic_error("failed to register module"); }

  auto scope_id = env.semantic_links.get_module_scope(module_id);

  if (!scope_id.is_valid()) {
    const auto builtin_id = env.builtin_module;

    if (!builtin_id.is_valid()) { throw std::logic_error("builtin module ID is invalid"); }

    const auto builtin_scope = env.semantic_links.get_module_scope(builtin_id);

    if (!builtin_scope.is_valid()) { throw std::logic_error("builtin module has no valid scope"); }

    scope_id = env.scopes.create_scope(ScopeKind::Module, builtin_scope);

    if (!scope_id.is_valid()) { throw std::logic_error("failed to create module scope"); }

    env.semantic_links.link_module_scope(module_id, scope_id);
  }

  node.module = module_id;
  node.scope = scope_id;

  context.stack.push(scope_id);

  if (context.stack.current() != scope_id) { throw std::logic_error("failed to enter module scope"); }

  ScopeGuard guard([this] { context.stack.pop(); });

  debug::Trace::log(debug::Category::SymbolCollector, "Module '{}' (scope {})", node.name.text, scope_id.index());

  for (const auto declaration_id : node.declarations) { collect_declaration(declaration_id); }
}

// void SymbolCollector::collect_module(hir::ModuleDeclaration &node) {
//   if (node.name.text.empty()) throw std::logic_error("module declaration has an empty name");

//   const auto module_id = context.get_env().modules.register_module(node.name.text);

//   if (!module_id.is_valid()) throw std::logic_error("failed to register module");

//   auto &module = context.get_env().modules.get(module_id);
//   auto scope_id = module.scope_id();

//   if (!scope_id.is_valid()) {
//     const auto builtin_id = context.get_env().builtin_module;

//     if (!builtin_id.is_valid()) throw std::logic_error("builtin module ID is invalid");

//     const auto builtin_scope = context.get_env().modules.get(builtin_id).scope_id();

//     if (!builtin_scope.is_valid()) throw std::logic_error("builtin module has no valid scope");

//     scope_id = context.get_env().scopes.create_scope(ScopeKind::Module, builtin_scope);

//     if (!scope_id.is_valid()) throw std::logic_error("failed to create module scope");

//     module.set_scope(scope_id);
//   }

//   node.module = module_id;
//   node.scope = scope_id;

//   context.stack.push(scope_id);

//   if (context.stack.current() != scope_id) throw std::logic_error("failed to enter module scope");

//   ScopeGuard guard([this] { context.stack.pop(); });

//   debug::Trace::log(debug::Category::SymbolCollector, "Module '{}' (scope {})", node.name.text, scope_id.index());

//   for (const auto declaration_id : node.declarations) collect_declaration(declaration_id);
// }

void SymbolCollector::collect_function(hir::FunctionDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Function, node.modifiers.has(Modifier::Export), node.name.info.slice);

  if (!node.symbol.is_valid()) return;

  const auto scope = enter_scope(ScopeKind::Function);

  if (!scope.is_valid()) throw std::logic_error("failed to create function scope");

  ScopeGuard guard([this] { context.stack.pop(); });

  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Function '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (const auto parameter : node.parameters) collect_pattern(parameter, SymbolKind::Parameter);

  collect_expression(node.body);
}

void SymbolCollector::collect_variable(hir::VariableDeclaration &node) {
  collect_pattern(node.pattern, SymbolKind::Variable);
  collect_expression(node.initializer);
}

void SymbolCollector::collect_struct(hir::StructDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Struct, node.modifiers.has(Modifier::Export), node.name.info.slice);

  if (!node.symbol.is_valid()) return;

  const auto scope = enter_scope(ScopeKind::Struct);

  if (!scope.is_valid()) throw std::logic_error("failed to create struct scope");

  ScopeGuard guard([this] { context.stack.pop(); });

  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Struct '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (auto &field : node.fields) {
    field.symbol = declare_symbol(field.name.text, SymbolKind::Field, false, field.name.info.slice);

    if (field.symbol.is_valid()) { debug::Trace::log(debug::Category::SymbolCollector, "Field '{}' -> symbol {}", field.name.text, field.symbol.index()); }
  }
}

void SymbolCollector::collect_enum(hir::EnumDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Enum, node.modifiers.has(Modifier::Export), node.name.info.slice);

  if (!node.symbol.is_valid()) return;

  const auto scope = enter_scope(ScopeKind::Enum);

  if (!scope.is_valid()) throw std::logic_error("failed to create enum scope");

  ScopeGuard guard([this] { context.stack.pop(); });

  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Enum '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (auto &variant : node.variants) {
    variant.symbol = declare_symbol(variant.name.text, SymbolKind::EnumVariant, false, variant.name.info.slice);

    if (variant.symbol.is_valid()) { debug::Trace::log(debug::Category::SymbolCollector, "Variant '{}' -> symbol {}", variant.name.text, variant.symbol.index()); }
  }
}

void SymbolCollector::collect_capability(hir::CapabilityDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Capability, node.modifiers.has(Modifier::Export), node.name.info.slice);

  if (!node.symbol.is_valid()) return;

  const auto scope = enter_scope(ScopeKind::Capability);

  if (!scope.is_valid()) throw std::logic_error("failed to create capability scope");

  ScopeGuard guard([this] { context.stack.pop(); });

  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Capability '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (const auto member : node.members) collect_declaration(member);
}

void SymbolCollector::collect_impl(hir::ImplementationDeclaration &node) {
  const auto scope = enter_scope(ScopeKind::Impl);

  if (!scope.is_valid()) throw std::logic_error("failed to create implementation scope");

  ScopeGuard guard([this] { context.stack.pop(); });

  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Impl (scope {})", scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (const auto member : node.members) collect_declaration(member);
}

void SymbolCollector::collect_type(hir::TypeDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Type, node.modifiers.has(Modifier::Export), node.name.info.slice);

  if (!node.symbol.is_valid()) return;

  const auto scope = enter_scope(ScopeKind::Type);

  if (!scope.is_valid()) throw std::logic_error("failed to create type scope");

  ScopeGuard guard([this] { context.stack.pop(); });

  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector, "Type '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);
}

} // namespace celestia::semantic