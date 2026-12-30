#pragma once

#include "celestia/frontend/semantic/SemanticContext.hpp"

namespace celestia::semantic::resolver::diagnostics {

inline void report_unknown_module(SemanticContext &context, const hir::Path &path) {
  const auto location = core::source::SourceLocation{path.info.slice, &context.unit.source};

  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::UnknownModule,
      .primary = location,
      .arguments = {path.get_str()},
      .labels = {diagnostic::label(location, diagnostic::LabelCode::Location)},
  });
}

inline void report_undefined_symbol(SemanticContext &context, const hir::Path &path) {
  const auto location = core::source::SourceLocation{path.info.slice, &context.unit.source};

  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::UndefinedSymbol,
      .primary = location,
      .arguments = {path.get_str()},
      .labels = {diagnostic::label(location, diagnostic::LabelCode::Location)},
  });
}

} // namespace celestia::semantic::resolver::diagnostics
