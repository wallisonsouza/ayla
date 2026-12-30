#pragma once

#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic {

struct FlowResult {
  bool falls_through = true;
  bool returns = false;
  bool diverges = false;
  bool breaks = false;
  bool continues = false;
  SourceSlice missing_return_slice{};
};

class FlowAnalyzer {
public:
  explicit FlowAnalyzer(SemanticContext &context);

  FlowResult analyze(hir::ExprId id);
  FlowResult analyze(hir::StmtId id);
  bool has_value_return(hir::ExprId id) const;

private:
  FlowResult analyze_expression(hir::ExprId id);
  FlowResult analyze_statement(hir::StmtId id);
  FlowResult analyze_block(hir::BlockExpression &node);
  FlowResult analyze_item(const hir::BlockItem &item);

  void append(FlowResult &flow, FlowResult next);

  SourceSlice get_item_slice(const hir::BlockItem &item) const;
  SourceSlice get_expression_slice(hir::ExprId id) const;
  bool has_slice(SourceSlice slice) const;
  SourceSlice get_slice(const hir::BlockItem &item) const;

  SemanticContext &context;
  hir::HIR &hir_;
};

} // namespace celestia::semantic