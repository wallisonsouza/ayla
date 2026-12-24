#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic::resolver::diagnostics {

inline void report_undefined_symbol(SemanticContext &context, const hir::Name &name) {
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::UndefinedSymbol,
      .primary = core::source::SourceLocation{name.info.slice, &context.unit.source},
      .arguments = {name.text},
      .labels = {diagnostic::label(core::source::SourceLocation{name.info.slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}

} // namespace celestia::semantic::resolver::diagnostics