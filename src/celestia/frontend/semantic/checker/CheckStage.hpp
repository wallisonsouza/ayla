#pragma once

#include "celestia/compiler/Stage.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::compiler {

class CheckStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    semantic::SemanticContext context(compiler, unit);
    semantic::TypeChecker checker(context);
    checker.check_root();
  }
};

} // namespace celestia::compiler
