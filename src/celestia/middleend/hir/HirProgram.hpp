#pragma once

#include "celestia/middleend/hir/HirArena.hpp"
#include "celestia/middleend/hir/HirNode.hpp"

namespace celestia::hir {

struct HIR {
  Arena<Expression, ExprId> expressions;
  Arena<Statement, StmtId> statements;
  Arena<Declaration, DeclId> declarations;
  Arena<Pattern, PatternId> patterns;
  Arena<TypeExpression, TypeExprId> types;
  std::vector<DeclId> root_modules;
};


} // namespace celestia::hir
