#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/frontend/semantic/resolver/ResolverDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"
#include "debug/Trace.hpp"

namespace celestia::semantic {

Resolver::Resolver(SemanticContext &context) : context(context), hir_(*context.unit.hir), stack(ScopeId::invalid()) {}

void Resolver::resolve_root() {
  debug::Trace::header(debug::Category::Resolver, "Resolving {} root modules", hir_.root_modules.size());
  for (const auto module_id : hir_.root_modules) {
    if (module_id.is_valid()) resolve_declaration(module_id);
  }
}

SymbolId Resolver::require_symbol(const hir::Name &name, ScopeId scope_id) {
  if (name.text.empty() || !scope_id.is_valid()) return SymbolId::invalid();

  const auto symbol = ScopeLookup::lookup(context.get_env(), scope_id, name.text);
  if (symbol.is_valid()) {
    const auto &resolved = context.get_env().symbols.get(symbol);
    
  } else {
    resolver::diagnostics::report_undefined_symbol(context, name);

    
  }
  return symbol;
}

void Resolver::set_owner(SymbolId symbol) {
  if (!symbol.is_valid() || !current_module.is_valid()) return;
  context.get_env().symbols.get(symbol).module = current_module;
}

} // namespace celestia::semantic
