#pragma once

#include "Symbol.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace celestia::semantic {

struct SymbolManager {
private:
  uint32_t next_id = 0;
  std::vector<Symbol> symbols;

public:
  SymbolId create_symbol(const std::string &name, SymbolKind kind, bool exported = false, core::source::SourceLocation declaration = {}) {
    if (next_id == SymbolId::INVALID) { throw std::runtime_error("SymbolId overflow"); }

    SymbolId id(next_id++);

    symbols.emplace_back(id, name, kind, exported, declaration);

    return id;
  }

  Symbol &get(SymbolId id) {
    if (!id.is_valid()) { throw std::runtime_error("invalid SymbolId"); }

    const auto index = id.index();

    if (index >= symbols.size()) { throw std::runtime_error("invalid SymbolId"); }

    return symbols[index];
  }

  const Symbol &get(SymbolId id) const {
    if (!id.is_valid()) { throw std::runtime_error("invalid SymbolId"); }

    const auto index = id.index();

    if (index >= symbols.size()) { throw std::runtime_error("invalid SymbolId"); }

    return symbols[index];
  }

  size_t size() const { return symbols.size(); }
};
} // namespace celestia::semantic