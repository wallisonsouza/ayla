#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/statements/StatementNode.hpp"

namespace celestia::ast {

struct ExpressionStatement : Statement {
  Expression *expression;

  explicit ExpressionStatement(Expression *expr) : Statement(NodeKind::ExpressionStatement), expression(expr) {}
};

} // namespace celestia::ast
