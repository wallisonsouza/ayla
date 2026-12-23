#pragma once

#include "celestia/core/visitor/Stage.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/middleend/hir/HirBuilder.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

namespace celestia::semantic {

class CheckStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {

    // SemanticContext ctx(compiler, unit);

    // TypeChecker checker(ctx);

    // checker.check(unit.root);

    // // Materialize a typed/resolved representation only after semantic analysis
    // // has populated the AST-to-semantic associations.
    // celestia::hir::Builder builder(unit.semantic);
    // unit.hir = std::make_unique<celestia::hir::HIR>(builder.build(unit.root));
  }
};

} // namespace celestia::semantic