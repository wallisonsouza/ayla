#pragma once

#include "celestia/core/visitor/Stage.hpp"
#include "celestia/frontend/semantic/resolver/Resolver.hpp"

namespace celestia::semantic {

class ResolverStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    SemanticContext context(compiler, unit);
    Resolver resolver(context);
    resolver.resolve_root();
  }
};

} // namespace celestia::semantic
