
#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic::collector::diagnostics {

inline void report_redeclaration(SemanticContext &context, SymbolId symbol_id, SourceSlice slice) {
  const auto &existing = context.get_env().symbols.get(symbol_id);

  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::RedefinedSymbol,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {symbol_id},
      .labels = {
          diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::ConflictingDeclaration),
          diagnostic::label(existing.declaration, diagnostic::LabelCode::PreviousDeclaration),
      },
  });
}

} // namespace celestia::semantic::collector::diagnostics
