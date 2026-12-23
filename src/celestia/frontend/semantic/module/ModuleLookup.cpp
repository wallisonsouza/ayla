#include "celestia/frontend/semantic/module/ModuleLookup.hpp"

#include "celestia/frontend/ast/names/Name.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"

#include <cassert>

namespace celestia::semantic {

SymbolId NameLookup::lookup(const CompilerEnvironment &env, ast::NameNode *name, ScopeId scope) {
  assert(name);
  return ScopeLookup::lookup(env, scope, name->get_str());
}

} // namespace celestia::semantic
