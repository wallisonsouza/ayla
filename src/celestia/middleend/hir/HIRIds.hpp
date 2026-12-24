#pragma once

#include "celestia/core/ids/Id.hpp"

namespace celestia::hir {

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
