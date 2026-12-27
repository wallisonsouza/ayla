#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/middleend/ir/IRContext.hpp"
#include <unordered_map>

namespace celestia::lowering {
struct LoweringContext {
  ir::IRContext &ir;
  compiler::Compiler &compiler;
  compiler::CompilationUnit &unit;
  hir::HIR &hir;
  ir::FunctionId function = ir::FunctionId::invalid();
  ir::BlockId block = ir::BlockId::invalid();
  std::unordered_map<semantic::SymbolId, ir::ValueId> values;
  std::unordered_map<semantic::SymbolId, ir::FunctionId> functions;
  std::unordered_map<semantic::TypeId, ir::TypeId> types;

  LoweringContext(ir::IRContext &ir_context, compiler::Compiler &compiler_ref,
                  compiler::CompilationUnit &compilation_unit)
      : ir(ir_context), compiler(compiler_ref), unit(compilation_unit), hir(*compilation_unit.hir) {}
};
} // namespace celestia::lowering