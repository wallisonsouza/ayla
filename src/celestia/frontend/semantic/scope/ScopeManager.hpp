#include "celestia/core/memory/Arena.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/frontend/semantic/scope/Scope.hpp"

#include <cassert>
#include <vector>

namespace celestia::semantic {

class ScopeManager {
private:
  core::memory::Arena arena;
  std::vector<Scope *> scopes;

public:
  ScopeId create_scope(ScopeKind kind, ScopeId parent = ScopeId::invalid()) {

    auto *scope = arena.alloc<Scope>(kind, parent);

    ScopeId id{static_cast<uint32_t>(scopes.size())};

    assert(id.is_valid());

    scope->id = id;
    scopes.push_back(scope);

    return id;
  }

  Scope &get(ScopeId id) { return *scopes.at(id.index()); }

  const Scope &get(ScopeId id) const { return *scopes.at(id.index()); }
};
} // namespace celestia::semantic