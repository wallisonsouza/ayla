#pragma once

#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/module/ModuleId.hpp"

#include <string>
#include <unordered_map>

namespace celestia::semantic {

class SemanticLinks {
public:
  void link_module_scope(module::ModuleId module, ScopeId scope) {
    if (!module.is_valid() || !scope.is_valid()) { return; }

    module_scopes_[module] = scope;
  }

  ScopeId get_module_scope(module::ModuleId module) const {
    auto it = module_scopes_.find(module);

    if (it == module_scopes_.end()) { return ScopeId::invalid(); }

    return it->second;
  }

  bool has_module_scope(module::ModuleId module) const { return module_scopes_.contains(module); }

  void unlink_module_scope(module::ModuleId module) { module_scopes_.erase(module); }

  void clear() {
    module_scopes_.clear();
    module_aliases_.clear();
    symbol_scopes_.clear();
  }

  void link_module_alias(module::ModuleId owner, std::string alias, module::ModuleId target) {
    if (!owner.is_valid() || !target.is_valid() || alias.empty()) return;

    module_aliases_[owner][std::move(alias)] = target;
  }

  module::ModuleId get_module_alias(module::ModuleId owner, std::string_view alias) const {
    auto module_it = module_aliases_.find(owner);

    if (module_it == module_aliases_.end()) return module::ModuleId::invalid();

    auto alias_it = module_it->second.find(std::string(alias));

    if (alias_it == module_it->second.end()) return module::ModuleId::invalid();

    return alias_it->second;
  }

  bool has_module_alias(module::ModuleId owner, std::string_view alias) const { return get_module_alias(owner, alias).is_valid(); }

  void link_symbol_scope(SymbolId symbol, ScopeId scope) {
    if (!symbol.is_valid() || !scope.is_valid()) return;

    symbol_scopes_[symbol] = scope;
  }

  ScopeId get_symbol_scope(SymbolId symbol) const {
    auto it = symbol_scopes_.find(symbol);

    if (it == symbol_scopes_.end()) return ScopeId::invalid();

    return it->second;
  }

  bool has_symbol_scope(SymbolId symbol) const { return symbol_scopes_.contains(symbol); }

  void unlink_symbol_scope(SymbolId symbol) { symbol_scopes_.erase(symbol); }

private:
  std::unordered_map<module::ModuleId, ScopeId> module_scopes_;
  std::unordered_map<SymbolId, ScopeId> symbol_scopes_;
  std::unordered_map<module::ModuleId, std::unordered_map<std::string, module::ModuleId>> module_aliases_;
};

} // namespace celestia::semantic