#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/compiler/ContextStack.hpp"

namespace celestia::semantic {

struct SemanticContext {

  compiler::Compiler &compiler;
  compiler::CompilationUnit &unit;

  ContextStack<ScopeId> stack;

  SemanticContext(compiler::Compiler &compiler, compiler::CompilationUnit &unit) : compiler(compiler), unit(unit), stack(ScopeId::invalid()) {}

  CompilerEnvironment &get_env() { return compiler.environment(); }

  const CompilerEnvironment &get_env() const { return compiler.environment(); }

  const SourceSlice &diagnostic_slice() {

    if (auto *token = unit.tokens.current()) return token->slice;

    if (auto *token = unit.tokens.previous()) return token->slice;

    static SourceSlice empty{};

    return empty;
  }
};

} // namespace celestia::semantic