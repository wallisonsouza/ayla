#pragma once

#include "celestia/middleend/ir/IRProgram.hpp"

namespace celestia::ir {

// Removes forwarding blocks without changing the CFG or Phi semantics.
// A forwarding block is removable only when it has exactly one predecessor.
class CFGSimplifier {
public:
  explicit CFGSimplifier(IRProgram &program) : program_(program) {}
  void run();

private:
  IRProgram &program_;
  bool simplify_function(IRModule &module, Function &function);
};

} // namespace celestia::ir
