#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include <vector>

namespace celestia::ast {

struct CallExpressionNode : Expression {
  Expression *callee;
  std::vector<Expression *> arguments;

  CallExpressionNode(Expression *callee, std::vector<Expression *> arguments) : Expression(NodeKind::Call), callee(callee), arguments(std::move(arguments)) {}
};
} // namespace celestia::ast