#pragma once

#include <cstdint>
#include <limits>

namespace celestia::hir {

template <typename Tag> struct Id {
  uint32_t value = invalid_value();

  static constexpr uint32_t invalid_value() { return std::numeric_limits<uint32_t>::max(); }
  static constexpr Id invalid() { return {}; }
  [[nodiscard]] constexpr bool is_valid() const { return value != invalid_value(); }
  friend constexpr bool operator==(Id, Id) = default;
};

struct ExprTag;
struct StmtTag;
struct DeclTag;
struct PatternTag;
struct TypeExprTag;

using ExprId = Id<ExprTag>;
using StmtId = Id<StmtTag>;
using DeclId = Id<DeclTag>;
using PatternId = Id<PatternTag>;
using TypeExprId = Id<TypeExprTag>;

} // namespace celestia::hir
