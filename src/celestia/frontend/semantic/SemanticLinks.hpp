#pragma once

#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/module/ModuleId.hpp"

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

  void clear() { module_scopes_.clear(); }

private:
  std::unordered_map<module::ModuleId, ScopeId> module_scopes_;
};

} // namespace celestia::semantic