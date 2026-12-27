#pragma once

#include "celestia/diagnostic/Diagnostic.hpp"

#include <cstddef>
#include <vector>

namespace diagnostic {

class DiagnosticContext {
public:
  void report(Diagnostic diagnostic) { diagnostics.push_back(std::move(diagnostic)); }

  [[nodiscard]] std::size_t checkpoint() const noexcept { return diagnostics.size(); }

  void rollback(std::size_t checkpoint) {
    if (checkpoint <= diagnostics.size()) diagnostics.resize(checkpoint);
  }

  bool has_errors() const {
    for (const auto &diag : diagnostics) {
      if (diag.severity == Severity::Error) return true;
    }

    return false;
  }

  const std::vector<Diagnostic> &all() const { return diagnostics; }

private:
  std::vector<Diagnostic> diagnostics;
};

} // namespace diagnostic