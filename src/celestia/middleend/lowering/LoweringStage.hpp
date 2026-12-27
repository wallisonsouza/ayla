#pragma once

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/middleend/lowering/Lowering.hpp"

namespace celestia::compiler {
class LoweringStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;
    for (auto module_id:unit.hir->root_modules) {
      const auto *module=std::get_if<hir::ModuleDeclaration>(&unit.hir->declarations.get(module_id));
      if (!module || !module->module.is_valid()) continue;
      auto ir_module=compiler.get_or_create_ir_module(module->module,module->name.text);
      if (!ir_module.is_valid()) continue;
      ir::IRContext ir_context(compiler.ir_program(),ir_module);
      lowering::LoweringContext context(ir_context,compiler,unit);
      lowering::Lowering lowering(context);
      lowering.lower_module(module_id);
    }
  }
};
} // namespace celestia::compiler