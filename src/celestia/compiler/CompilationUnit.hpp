#pragma once

#include "celestia/compiler/CompileFlags.hpp"
#include "celestia/core/source/Source.hpp"
#include "celestia/core/token/token_stream.hpp"
#include "celestia/diagnostic/DiagnosticContext.hpp"
#include "celestia/frontend/ast/RootNode.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <memory>

namespace celestia::compiler {

struct CompilationTag {};
using CompilationUnitId = Id<CompilationTag>;

struct CompilationUnit {

  CompilationUnitId id;

  core::source::Source &source;

  core::memory::Arena arena;

  diagnostic::DiagnosticContext diagnostics;

  core::token::TokenStream tokens;

  ast::RootNode *root = nullptr;

  CompileFlags flags = CompileFlags::None;

  std::vector<module::ModuleId> modules;

  std::unique_ptr<hir::HIR> hir;

  CompilationUnit(core::source::Source &source) : source(source) {}
};
} // namespace celestia::compiler
