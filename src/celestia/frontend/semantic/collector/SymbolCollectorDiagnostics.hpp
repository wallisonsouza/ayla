
#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic::collector::diagnostics {

inline void report_redeclaration(SemanticContext &context, SymbolId symbol_id, SourceSlice slice) {

  context.unit.diagnostics.report({

      .severity = diagnostic::Severity::Error,

      .code = diagnostic::DiagnosticCode::RedefinedSymbol,
      .primary_slice = slice,

      .arguments =
          {
              symbol_id,
          },

      .labels =
          {
              diagnostic::label(slice, diagnostic::LabelCode::ConflictingDeclaration),
          },

  });
}

} // namespace celestia::semantic::collector::diagnostics
