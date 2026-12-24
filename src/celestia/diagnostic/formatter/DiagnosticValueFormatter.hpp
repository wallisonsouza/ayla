#pragma once

#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/diagnostic/DiagnosticFormatContext.hpp"

#include <string>

namespace diagnostic {

class DiagnosticValueFormatter {
public:
  static std::string format(Token *token, const DiagnosticFormatContext &context);

  static std::string format(TokenKind kind, const DiagnosticFormatContext &context);

  static std::string format(const Expected &expected, const DiagnosticFormatContext &context);

  static std::string format(celestia::semantic::TypeId id, const DiagnosticFormatContext &context);

  static std::string format(celestia::semantic::SymbolId id, const DiagnosticFormatContext &context);

  template <typename T> static std::string format(const T &, const DiagnosticFormatContext &) { return "<unknown value>"; }
};

} // namespace diagnostic