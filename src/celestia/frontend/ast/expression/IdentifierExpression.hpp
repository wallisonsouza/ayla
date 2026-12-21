
#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/names/Identifier.hpp"

namespace celestia::ast {

struct IdentifierExpressionNode : Expression {

  Identifier *name;
  explicit IdentifierExpressionNode(Identifier *n) : Expression(NodeKind::IdentifierExpression), name(n){}

  
};
} // namespace celestia::ast*