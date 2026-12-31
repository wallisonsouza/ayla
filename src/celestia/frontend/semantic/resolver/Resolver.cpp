#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/frontend/semantic/resolver/ResolverDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
#include "debug/Trace.hpp"

#include <string>
#include <vector>

namespace celestia::semantic {

Resolver::Resolver(SemanticContext &context) : context(context), hir_(*context.unit.hir), stack(ScopeId::invalid()) {}

void Resolver::resolve_root() {
  debug::Trace::header(debug::Category::Resolver, "Resolving {} root modules", hir_.root_modules.size());
  for (const auto module_id : hir_.root_modules) {
    if (module_id.is_valid()) resolve_declaration(module_id);
  }
}

SymbolId Resolver::require_symbol(const hir::Path &path, ScopeId scope_id) {
  if (path.empty()) return SymbolId::invalid();

  if (path.size() == 1) {
    if (!scope_id.is_valid()) return SymbolId::invalid();
    const auto symbol = ScopeLookup::lookup(context.get_env(), scope_id, path.last().text);
    if (!symbol.is_valid()) resolver::diagnostics::report_undefined_symbol(context, path);
    return symbol;
  }

  const auto symbol = resolve_qualified_symbol(path);
  if (!symbol.is_valid()) resolver::diagnostics::report_undefined_symbol(context, path);
  return symbol;
}

SymbolId Resolver::resolve_qualified_symbol(const hir::Path &path) {
  if (path.size() < 2) return SymbolId::invalid();

  auto &env = context.get_env();

  module::ModuleId target = module::ModuleId::invalid();
  // std::size_t prefix_size = 0;

  // Check whether the first segment is an imported module alias.
  if (current_module.is_valid()) {
    target = env.semantic_links.get_module_alias(current_module, path.segments.front().text);

    // if (target.is_valid()) prefix_size = 1;
  }

  // Find the longest registered module prefix.
  if (!target.is_valid()) {
    for (std::size_t count = path.size() - 1; count > 0; --count) {
      hir::Path prefix;
      prefix.segments.assign(path.segments.begin(), path.segments.begin() + count);

      target = env.modules.find(prefix.get_str());

      if (target.is_valid()) {
        // prefix_size = count;
        break;
      }
    }
  }

  if (!target.is_valid()) return SymbolId::invalid();

  const auto scope = env.semantic_links.get_module_scope(target);
  if (!scope.is_valid()) return SymbolId::invalid();

  return ScopeLookup::lookup(env, scope, path.last().text);
}

// SymbolId Resolver::resolve_enum_variant(const hir::Path &path) {
//   if (path.size() != 2) { return SymbolId::invalid(); }

//   auto &env = context.get_env();

//   // Resolve Option no escopo atual.
//   const auto enum_symbol = ScopeLookup::lookup(env, stack.current(), path.segments.front().text);

//   if (!enum_symbol.is_valid()) { return SymbolId::invalid(); }

//   const auto &symbol = env.symbols.get(enum_symbol);

//   if (symbol.kind != SymbolKind::Enum) { return SymbolId::invalid(); }

//   // Recupera o escopo pertencente ao enum.
//   const auto enum_scope = /* obter escopo do enum */;

//   return ScopeLookup::find_local(env, enum_scope, path.last().text);
// }

void Resolver::set_owner(SymbolId symbol) {
  if (!symbol.is_valid() || !current_module.is_valid()) return;
  context.get_env().symbols.get(symbol).module = current_module;
}

} // namespace celestia::semantic
