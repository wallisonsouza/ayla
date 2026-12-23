#pragma once

#include "SymbolKind.hpp"
#include "celestia/core/modifiers/ModifierSet.hpp"
#include "celestia/core/modifiers/Visibility.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"

#include <string>
#include <utility>

struct Symbol {
  celestia::semantic::SymbolId id;
  celestia::semantic::ModuleId module = celestia::semantic::ModuleId::invalid();
  celestia::semantic::TypeId type = celestia::semantic::TypeId::invalid();
  SymbolKind kind;

  std::string name;
  Visibility visibility = Visibility::Private;
  ModifierSet modifiers;

  Symbol(celestia::semantic::SymbolId id, std::string name, SymbolKind kind,
         Visibility visibility, bool /*builtin*/)
      : id(id), kind(kind), name(std::move(name)), visibility(visibility) {}
};
