#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
#include "debug/Trace.hpp"
#include <iostream>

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
  if (!current_module.is_valid() || node.path.empty()) return;

  auto &env = context.get_env();
  const std::string module_name = node.path.get_str();
  auto imported_module = env.modules.find(module_name);
  if (!imported_module.is_valid()) {
    std::string dotted_name = module_name;
    for (std::size_t pos = 0; (pos = dotted_name.find("::", pos)) != std::string::npos;) {
      dotted_name.replace(pos, 2, ".");
      ++pos;
    }
    imported_module = env.modules.find(dotted_name);
  }

  if (!imported_module.is_valid()) {
    debug::Trace::log(debug::Category::Resolver, "Import '{}' failed: module not found", module_name);
    return;
  }

  const std::string alias = node.has_alias ? node.alias : node.path.last().text;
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
