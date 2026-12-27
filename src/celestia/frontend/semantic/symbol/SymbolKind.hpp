#pragma once

#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include <string_view>



constexpr std::string_view symbol_kind_name(celestia::semantic::SymbolKind kind) {
  switch (kind) {
  case celestia::semantic::SymbolKind::Type: return "type";
  case celestia::semantic::SymbolKind::Capability: return "capability";
  case celestia::semantic::SymbolKind::EnumVariant: return "enum variant";
  case celestia::semantic::SymbolKind::Enum: return "enum";
  case celestia::semantic::SymbolKind::Parameter: return "parameter";
  case celestia::semantic::SymbolKind::GenericParameter: return "generic parameter";
  case celestia::semantic::SymbolKind::Struct: return "struct";
  case celestia::semantic::SymbolKind::Field: return "field";
  case celestia::semantic::SymbolKind::Function: return "function";
  case celestia::semantic::SymbolKind::Variable: return "variable";
  case celestia::semantic::SymbolKind::Module: return "module";
  }

  return "unknown";
}