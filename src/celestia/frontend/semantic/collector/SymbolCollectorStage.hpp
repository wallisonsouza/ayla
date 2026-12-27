#pragma once

#include "celestia/compiler/Stage.hpp"
#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"

namespace celestia::compiler {

class SymbolCollectorStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {

    if (!unit.hir) return;

    semantic::SemanticContext ctx(compiler, unit);

    semantic::SymbolCollector collector(ctx);

    collector.collect();
  }
};
} // namespace celestia::compiler