
#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/names/Name.hpp"

namespace celestia::ast {

struct IdentifierExpressionNode : Expression {

  NameNode *name;
  explicit IdentifierExpressionNode(NameNode *n) : Expression(NodeKind::IdentifierExpression), name(n){}

  
};
} // namespace celestia::ast*