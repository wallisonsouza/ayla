#pragma once

#include "SymbolKind.hpp"
#include "celestia/core/source/SourceLocation.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/module/Module.hpp"

#include <string>
#include <utility>

struct Symbol {
  celestia::semantic::SymbolId id;
  celestia::module::ModuleId module = celestia::module::ModuleId::invalid();
  celestia::semantic::TypeId type = celestia::semantic::TypeId::invalid();
  SymbolKind kind;

  std::string name;
  bool exported = false;
  core::source::SourceLocation declaration;

  Symbol(celestia::semantic::SymbolId id, std::string name, SymbolKind kind, bool exported, core::source::SourceLocation declaration = {})
      : id(id), kind(kind), name(std::move(name)), exported(exported), declaration(declaration) {}
};
