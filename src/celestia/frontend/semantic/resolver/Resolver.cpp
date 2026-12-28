#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "celestia/frontend/semantic/resolver/ResolverDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"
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
  std::size_t prefix_size = 0;

  // An imported alias may identify the first module segment.
  if (current_module.is_valid()) {
    target = env.semantic_links.get_module_alias(current_module, path.segments.front().text);
    if (target.is_valid()) prefix_size = 1;
  }

  // Otherwise, find the longest registered module prefix. This supports
  // modules such as math::test even when no standalone "math" module exists.
  if (!target.is_valid()) {
    for (std::size_t count = path.size() - 1; count > 0; --count) {
      std::string dotted;
      std::string qualified;
      for (std::size_t i = 0; i < count; ++i) {
        if (i) { dotted += "."; qualified += "::"; }
        dotted += path.segments[i].text;
        qualified += path.segments[i].text;
      }

      target = env.modules.find(qualified);
      if (!target.is_valid()) target = env.modules.find(dotted);
      if (target.is_valid()) { prefix_size = count; break; }
    }
  }

  if (!target.is_valid()) return SymbolId::invalid();

  // Resolve any remaining intermediate module segments below an alias.
  for (std::size_t i = prefix_size; i + 1 < path.size(); ++i) {
    std::string nested_name;
    for (std::size_t j = 0; j <= i; ++j) {
      if (j) nested_name += ".";
      nested_name += path.segments[j].text;
    }
    auto nested = env.modules.find(nested_name);
    if (!nested.is_valid()) {
      nested_name.clear();
      for (std::size_t j = 0; j <= i; ++j) {
        if (j) nested_name += "::";
        nested_name += path.segments[j].text;
      }
      nested = env.modules.find(nested_name);
    }
    if (nested.is_valid()) target = nested;
  }

  const auto scope = env.semantic_links.get_module_scope(target);
  if (!scope.is_valid()) return SymbolId::invalid();
  return ScopeLookup::lookup(env, scope, path.last().text);
}

void Resolver::set_owner(SymbolId symbol) {
  if (!symbol.is_valid() || !current_module.is_valid()) return;
  context.get_env().symbols.get(symbol).module = current_module;
}

} // namespace celestia::semantic
