#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic::resolver::diagnostics {

inline void report_undefined_symbol(SemanticContext &context, const hir::Name &name) {
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::UndefinedSymbol,
      .primary_slice = name.info.slice,
      .arguments = {name.text},
      .labels = {diagnostic::label(name.info.slice, diagnostic::LabelCode::Location)},
  });
}

} // namespace celestia::semantic::resolver::diagnostics