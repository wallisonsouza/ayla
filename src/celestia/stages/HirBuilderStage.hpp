#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/core/visitor/Stage.hpp"
#include "celestia/middleend/hir/HirBuilder.hpp"

#include <memory>

class HirBuilderStage : public Stage {
public:
  void run(Compiler &, CompilationUnit &unit) override {
    if (!unit.root) {
      unit.hir.reset();
      return;
    }

    celestia::hir::Builder builder;
    unit.hir = std::make_unique<celestia::hir::HIR>(builder.build(unit.root));
  }
};
