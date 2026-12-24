#pragma once
#include "celestia/core/modifiers/Modifier.hpp"
#include "celestia/core/token/Location.hpp"
#include <vector>

struct ModifierInfo {
  Modifier modifier = Modifier::None;
  SourceSlice slice{};
};

struct Modifiers {
  Modifier flags = Modifier::None;
  std::vector<ModifierInfo> locations;

  constexpr bool has(Modifier modifier) const { return (flags & modifier) != Modifier::None; }

  void add(Modifier modifier, SourceSlice slice) {
    flags = flags | modifier;
    locations.push_back(ModifierInfo{modifier, slice});
  }

  const SourceSlice *find(Modifier modifier) const {
    for (const auto &location : locations) {
      if (location.modifier == modifier) return &location.slice;
    }
    return nullptr;
  }
};
