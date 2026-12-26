#pragma once

#include "celestia/core/source/SourceLocation.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/module/ModuleId.hpp"

#include <string>
#include <utility>

namespace celestia::semantic {

enum class SymbolKind { Type, Capability, EnumVariant, Enum, Parameter, GenericParameter, Struct, Field, Function, Variable, Module };

struct Symbol {
  SymbolId id;
  module::ModuleId module = module::ModuleId::invalid();
  TypeId type = TypeId::invalid();
  SymbolKind kind;

  std::string name;
  bool exported = false;
  core::source::SourceLocation declaration;

  Symbol(SymbolId id, std::string name, SymbolKind kind, bool exported, core::source::SourceLocation declaration = {})
      : id(id), kind(kind), name(std::move(name)), exported(exported), declaration(declaration) {}
};

} // namespace celestia::semantic
