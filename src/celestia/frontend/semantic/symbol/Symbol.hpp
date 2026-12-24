#pragma once

#include "SymbolKind.hpp"
#include "celestia/core/modifiers/ModifierSet.hpp"
#include "celestia/core/token/Location.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"

#include <string>
#include <utility>

namespace core::source { struct Source; }

struct Symbol {
  celestia::semantic::SymbolId id;
  celestia::semantic::ModuleId module = celestia::semantic::ModuleId::invalid();
  celestia::semantic::TypeId type = celestia::semantic::TypeId::invalid();
  SymbolKind kind;

  std::string name;
  bool exported = false;
  ModifierSet modifiers;

  SourceSlice declaration;
  const core::source::Source *source = nullptr;

  Symbol(celestia::semantic::SymbolId id, std::string name, SymbolKind kind, bool exported,
         SourceSlice declaration = SourceSlice::EMPTY, const core::source::Source *source = nullptr)
      : id(id), kind(kind), name(std::move(name)), exported(exported), declaration(declaration), source(source) {}
};
