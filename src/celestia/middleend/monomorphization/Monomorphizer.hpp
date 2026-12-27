#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

namespace celestia::monomorphization {

class Monomorphizer {
public:
  // Collects concrete applications and materializes one specialized HIR
  // function for each distinct function/type-argument combination.
  void run(hir::HIR &program, CompilerEnvironment &environment) const;
};

} // namespace celestia::monomorphization
