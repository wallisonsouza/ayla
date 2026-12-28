#pragma once

#include <string>
#include <vector>

#include "celestia/middleend/ir/IRProgram.hpp"

namespace celestia::ir {

// Validates the structural invariants of an IR program. Verification is
// read-only: it never repairs or mutates the program.
class IRVerifier {
public:
  explicit IRVerifier(const IRProgram &program) : program_(program) {}

  std::vector<std::string> verify() const;

private:
  const IRProgram &program_;
};

} // namespace celestia::ir
