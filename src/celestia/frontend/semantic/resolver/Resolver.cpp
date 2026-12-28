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

SymbolId Resolver::require_symbol(const hir::Name &name, ScopeId scope_id) {
  if (name.text.empty()) return SymbolId::invalid();

  if (name.text.find("::") != std::string::npos) {
    const auto symbol = resolve_qualified_symbol(name);
    if (!symbol.is_valid()) resolver::diagnostics::report_undefined_symbol(context, name);
    return symbol;
  }

  if (!scope_id.is_valid()) return SymbolId::invalid();
  const auto symbol = ScopeLookup::lookup(context.get_env(), scope_id, name.text);
  if (!symbol.is_valid()) resolver::diagnostics::report_undefined_symbol(context, name);
  return symbol;
}

SymbolId Resolver::resolve_qualified_symbol(const hir::Name &name) {
  std::vector<std::string> parts;
  std::size_t begin = 0;
  while (begin <= name.text.size()) {
    const auto end = name.text.find("::", begin);
    parts.push_back(name.text.substr(begin, end == std::string::npos ? std::string::npos : end - begin));
    if (end == std::string::npos) break;
    begin = end + 2;
  }
  if (parts.size() < 2 || parts.front().empty() || parts.back().empty()) return SymbolId::invalid();

  auto &env = context.get_env();
  auto target = current_module.is_valid()
      ? env.semantic_links.get_module_alias(current_module, parts.front())
      : module::ModuleId::invalid();
  if (!target.is_valid()) target = env.modules.find(parts.front());
  if (!target.is_valid()) return SymbolId::invalid();

  std::string module_name = parts.front();
  for (std::size_t i = 1; i + 1 < parts.size(); ++i) {
    module_name += "." + parts[i];
    auto nested = env.modules.find(module_name);
    if (!nested.is_valid()) {
      std::string qualified = parts.front();
      for (std::size_t j = 1; j <= i; ++j) qualified += "::" + parts[j];
      nested = env.modules.find(qualified);
    }
    if (nested.is_valid()) target = nested;
  }

  const auto scope = env.semantic_links.get_module_scope(target);
  if (!scope.is_valid()) return SymbolId::invalid();
  return ScopeLookup::lookup(env, scope, parts.back());
}

void Resolver::set_owner(SymbolId symbol) {
  if (!symbol.is_valid() || !current_module.is_valid()) return;
  context.get_env().symbols.get(symbol).module = current_module;
}

} // namespace celestia::semantic
