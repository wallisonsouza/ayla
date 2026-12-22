#pragma once

#include "celestia/compiler/CompileFlags.hpp"
#include "celestia/core/source/Source.hpp"
#include "celestia/core/token/token_stream.hpp"
#include "celestia/diagnostic/DiagnosticContext.hpp"
#include "celestia/frontend/ast/RootNode.hpp"
#include "celestia/frontend/semantic/SemanticInfo.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <memory>

struct CompilationUnit {

  celestia::semantic::CompilationUnitId id;

  core::source::Source &source;

  core::memory::Arena arena;

  diagnostic::DiagnosticContext diagnostics;

  core::token::TokenStream tokens;

  celestia::ast::RootNode *root = nullptr;

  CompileFlags flags = CompileFlags::None;

  std::vector<celestia::semantic::ModuleId> modules;

  celestia::semantic::SemanticInfo semantic;

  // Produced after semantic checking and consumed by middle-end stages.
  std::unique_ptr<celestia::hir::HirProgram> hir;

  void set_root(celestia::ast::RootNode *r) { root = r; }

  CompilationUnit(core::source::Source &source) : source(source) {}
};