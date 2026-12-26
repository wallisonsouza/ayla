#pragma once

#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/frontend/semantic/symbol/SymbolTable.hpp"

#include <string_view>

namespace celestia::semantic {

enum class ScopeKind { Module, Struct, Enum, Type, Capability, Impl, Function, Block };

struct Scope {

  SymbolTable symbols;
  ScopeKind kind;

  ScopeId id;
  ScopeId parent;

  explicit Scope(ScopeKind kind, ScopeId parent = ScopeId::invalid()) : kind(kind), parent(parent) {}

  bool has_symbol_local(std::string_view name) const { return symbols.contains(name); }
};

} // namespace celestia::semantic