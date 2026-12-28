#pragma once

#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic {

struct FlowResult {
  bool falls_through = true;
  bool returns = false;
  bool diverges = false;
  SourceSlice missing_return_slice{};
};

class FlowAnalyzer {
public:
  explicit FlowAnalyzer(SemanticContext &context);

  FlowResult analyze(hir::ExprId id);
  FlowResult analyze(hir::StmtId id);

private:
  FlowResult analyze_expression(hir::ExprId id);
  FlowResult analyze_statement(hir::StmtId id);
  FlowResult analyze_block(hir::BlockExpression &node);

  SourceSlice get_slice(const hir::BlockItem &item) const;

  SemanticContext &context;
  hir::HIR &hir_;
};

} // namespace celestia::semantic