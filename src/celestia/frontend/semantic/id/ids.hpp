#pragma once

#include "celestia/core/ids/Id.hpp"

namespace celestia::semantic {

struct SymbolIdTag {};
using SymbolId = Id<SymbolIdTag>;

struct TypeIdTag {};
using TypeId = Id<TypeIdTag>;

struct ScopeIdTag {};
using ScopeId = Id<ScopeIdTag>;



} // namespace celestia::semantic
