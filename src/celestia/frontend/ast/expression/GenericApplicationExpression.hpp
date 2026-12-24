#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/types/Type.hpp"

#include <utility>
#include <vector>

namespace celestia::ast {

struct GenericApplicationExpressionNode : Expression {
  Expression *expression;
  std::vector<Type *> arguments;

  GenericApplicationExpressionNode(Expression *expression, std::vector<Type *> arguments)
      : Expression(NodeKind::GenericApplication), expression(expression), arguments(std::move(arguments)) {}
};

} // namespace celestia::ast
