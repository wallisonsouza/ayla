#pragma once

#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/statements/StatementNode.hpp"

namespace celestia::ast {

struct ReturnStatement : Statement {
  Expression *value = nullptr;

  explicit ReturnStatement(Expression *value) : Statement(NodeKind::ReturnStatement), value(value) {}
};

struct BreakStatement : Statement {
  BreakStatement() : Statement(NodeKind::BreakStatement) {}
};

struct ContinueStatement : Statement {
  ContinueStatement() : Statement(NodeKind::ContinueStatement) {}
};

} // namespace celestia::ast