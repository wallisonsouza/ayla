#pragma once

#include "celestia/core/visitor/Stage.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::semantic {

class CheckStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    SemanticContext context(compiler, unit);
    TypeChecker checker(context);
    checker.check_root();
  }
};

} // namespace celestia::semantic
