#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/statements/StatementNode.hpp"

namespace celestia::ast {

struct ReturnStatement : Statement {
  Expression *value = nullptr;

  ReturnStatement(Expression *v) : Statement(NodeKind::ReturnStatement), value(v) {}
};

} // namespace celestia::ast
