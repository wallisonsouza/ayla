#pragma once

#include "celestia/core/visitor/Stage.hpp"
#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"

namespace celestia::semantic {

class SymbolCollectorStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {

    if (!unit.hir)
      return;

    SemanticContext ctx(compiler, unit);

    SymbolCollector collector(ctx);

    collector.collect();
  }
};
} // namespace celestia::semantic