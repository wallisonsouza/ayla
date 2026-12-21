#pragma once

#include "Declaration.hpp"
#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/patterns/PatternNode.hpp"

namespace celestia::ast {

struct VariableDeclaration : Declaration {
  PatternNode *pattern;
  Expression *initializer;

  VariableDeclaration(PatternNode *pattern, Expression *initializer) : Declaration(NodeKind::VariableDeclaration), pattern(pattern), initializer(initializer) {}
};

} // namespace celestia::ast