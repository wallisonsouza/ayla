#pragma once

#include "Declaration.hpp"
#include "celestia/ast/expression/Expression.hpp"
#include "celestia/ast/patterns/PatternNode.hpp"

namespace celestia::ast {

struct VariableDeclaration : Declaration {
  PatternNode *pattern;
  Expression *initializer;

  VariableDeclaration(PatternNode *pattern, Expression *initializer) : Declaration(NodeKind::VariableDeclaration), pattern(pattern), initializer(initializer) {}
};

} // namespace celestia::ast