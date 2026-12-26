#pragma once

#include "celestia/compiler/Stage.hpp"
#include "celestia/frontend/semantic/resolver/Resolver.hpp"

namespace celestia::compiler {

class ResolverStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    semantic::SemanticContext context(compiler, unit);
    semantic::Resolver resolver(context);
    resolver.resolve_root();
  }
};

} // namespace celestia::semantic
