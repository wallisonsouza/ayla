#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/middleend/hir/HirBuilder.hpp"

#include <memory>

class HirBuilderStage : public celestia::compiler::Stage {
public:
  void run(celestia::compiler::Compiler &, celestia::compiler::CompilationUnit &unit) override {
    if (!unit.root) {
      unit.hir.reset();
      return;
    }

    celestia::hir::Builder builder;
    unit.hir = std::make_unique<celestia::hir::HIR>(builder.build(unit.root));
  }
};
