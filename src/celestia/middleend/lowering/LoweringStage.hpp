#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/middleend/lowering/Lowering.hpp"
#include "celestia/middleend/ir/opt/CFGSimplifier.hpp"

namespace celestia::compiler {
class LoweringStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    // Declare every function before lowering any body. Function IDs are
    // module-local, so the compiler registry stores both module and function.
    for (const auto &loaded : compiler.environment().units.all()) {
      if (!loaded || !loaded->hir) continue;
      for (const auto module_id : loaded->hir->root_modules) {
        const auto *module=std::get_if<hir::ModuleDeclaration>(&loaded->hir->declarations.get(module_id));
        if (!module || !module->module.is_valid()) continue;
        const auto ir_module=compiler.get_or_create_ir_module(module->module,module->name.text);
        if (!ir_module.is_valid()) continue;
        ir::IRContext ir_context(compiler.ir_program(),ir_module);
        lowering::LoweringContext context(ir_context,compiler,*loaded);
        lowering::Lowering lowering(context);
        lowering.declare_module_functions(module_id);
      }
    }

    // Bodies are lowered with their owning module context after all symbols
    // have stable IR references, enabling calls across compilation units.
    for (const auto module_id : unit.hir->root_modules) {
      const auto *module=std::get_if<hir::ModuleDeclaration>(&unit.hir->declarations.get(module_id));
      if (!module || !module->module.is_valid()) continue;
      const auto ir_module=compiler.get_or_create_ir_module(module->module,module->name.text);
      if (!ir_module.is_valid()) continue;
      ir::IRContext ir_context(compiler.ir_program(),ir_module);
      lowering::LoweringContext context(ir_context,compiler,unit);
      lowering::Lowering lowering(context);
      lowering.lower_module(module_id);
    }

    // Remove forwarding blocks after all function bodies have been lowered.
    ir::CFGSimplifier(compiler.ir_program()).run();
  }
};
} // namespace celestia::compiler