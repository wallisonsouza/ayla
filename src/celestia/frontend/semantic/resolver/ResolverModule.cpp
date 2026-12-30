#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/frontend/semantic/resolver/ResolverDiagnostics.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
#include "debug/Trace.hpp"

namespace celestia::semantic {

void Resolver::resolve_module(hir::ModuleDeclaration &node) {
  if (!node.scope.is_valid()) return;

  const auto previous_module = current_module;
  current_module = node.module;

  stack.push(node.scope);
  debug::Trace::log(debug::Category::Resolver, "Module '{}' -> module {} (scope {})", node.name.text, node.module.index(), node.scope.index());

  // Bind imports first so qualified references do not depend on declaration order.
  for (const auto declaration : node.declarations) {
    if (!declaration.is_valid()) continue;
    auto &item = hir_.declarations.get(declaration);
    if (auto *import = std::get_if<hir::ImportDeclaration>(&item)) resolve_import(*import);
  }

  for (const auto declaration : node.declarations) {
    if (!declaration.is_valid()) continue;
    auto &item = hir_.declarations.get(declaration);
    if (!std::holds_alternative<hir::ImportDeclaration>(item)) resolve_declaration(declaration);
  }

  stack.pop();
  current_module = previous_module;
}

void Resolver::resolve_import(hir::ImportDeclaration &node) {
  if (!current_module.is_valid()) return;

  if (node.path.empty()) {
    resolver::diagnostics::report_unknown_module(context, node.path);
    return;
  }

  const auto module_name = node.path.get_str();
  auto &env = context.get_env();
  const auto imported_module = env.modules.find(module_name);

  if (!imported_module.is_valid() || env.index.files(imported_module).empty()) {
    debug::Trace::log(debug::Category::Resolver, "Import '{}' failed: module not found", module_name);
    resolver::diagnostics::report_unknown_module(context, node.path);
    return;
  }

  const auto alias = node.has_alias ? node.alias : node.path.last().text;
  if (alias.empty()) return;

  auto &links = env.semantic_links;

  if (links.has_module_alias(current_module, alias)) {
    debug::Trace::log(debug::Category::Resolver, "Import '{}' failed: alias '{}' already exists", module_name, alias);
    return;
  }

  links.link_module_alias(current_module, alias, imported_module);
  env.modules.get(current_module).add_import(imported_module);

  debug::Trace::log(debug::Category::Resolver, "Import '{}' as '{}' -> module {}", module_name, alias, imported_module.index());
}

} // namespace celestia::semantic
