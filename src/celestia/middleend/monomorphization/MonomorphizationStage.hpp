#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/middleend/monomorphization/Monomorphizer.hpp"

namespace celestia::compiler {

class MonomorphizationStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    monomorphization::Monomorphizer monomorphizer;
    monomorphizer.run(*unit.hir, compiler.environment());
  }
};

} // namespace celestia::compiler
