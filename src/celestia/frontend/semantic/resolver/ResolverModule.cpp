#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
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

void Resolver::resolve_import(hir::ImportDeclaration &node) {

//   if (!node.symbol.is_valid()) return;

//   auto symbol = context.get_env().symbols.get(node.symbol);

//   if( !symbol.module.is_valid()) return;

//   auto mod = context.get_env().semantic_links.get_module_scope(symbol.module);

//   if (!node.module.is_valid()) {
//     // TODO: diagnóstico de módulo não encontrado.
//     return;
//   }

//   const auto alias = node.has_alias ? node.alias : node.name.text;

//   // Registrar alias -> ModuleId no contexto do módulo atual.

//   debug::Trace::log(debug::Category::Resolver, "Import '{}' as '{}' -> module {}", node.name.text, alias, node.module.index());
}

} // namespace celestia::semantic
