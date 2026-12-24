// #pragma once

// #include "celestia/compiler/CompilationUnit.hpp"
// #include "celestia/compiler/Compiler.hpp"
// #include "celestia/middleend/ir/IRContext.hpp"

// namespace celestia::lowering {

// class LoweringContext {
// public:
//   ir::IRContext &ir;
//   Compiler &compiler;
//   CompilationUnit &unit;

//   std::unordered_map<semantic::TypeId, ir::TypeId> type_map;

//   std::unordered_map<semantic::SymbolId, ir::FunctionId> function_map;

//   std::unordered_map<semantic::SymbolId, ir::ValueId> value_map;

//   LoweringContext(ir::IRContext &ir, Compiler &compiler, CompilationUnit &unit) : ir(ir), compiler(compiler), unit(unit) {}

//   ir::IRModule &module() { return ir.get_program().get_module(ir.module_id); }

//   const ir::IRModule &module() const { return ir.get_program().get_module(ir.module_id); }

//   ir::IRGlobalContext &global() { return ir.get_global(); }

//   const ir::IRGlobalContext &global() const { return ir.get_global(); }

//   //   semantic::Environment &environment() { return compiler.environment(); }
// };

// } // namespace celestia::lowering