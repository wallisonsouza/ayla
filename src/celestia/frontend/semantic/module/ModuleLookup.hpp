#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"

namespace celestia::semantic {

class NameLookup {
public:
  static SymbolId lookup(const CompilerEnvironment &env, ast::NameNode *name, ScopeId scope);
};

} // namespace celestia::semantic
