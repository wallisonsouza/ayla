#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/middleend/lowering/Lowering.hpp"

namespace celestia::compiler {
class LoweringStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {

    if (!unit.root || unit.root->modules.empty()) return;

    // The checked HIR is now the canonical semantic snapshot for the unit.
    // Legacy lowering remains AST-backed until each lowering handler is migrated.
    if (!unit.hir) return;

    // auto &program = compiler.ir_program();

    // for (auto *mod : unit.root->modules) {

    //   if (!mod) continue;

    //   // Recuperar o ModuleId semântico da declaração.
    //   const auto module_id = unit.semantic.module(mod);

    //   if (!module_id.is_valid()) continue;

    //   // Obter ou criar o módulo IR correspondente.
    //   auto ir_module_id = compiler.get_ir_module(module_id);

    //   if (!ir_module_id.is_valid()) ir_module_id = compiler.create_ir_module(module_id);

    //   if (!ir_module_id.is_valid()) continue;

    //   celestia::ir::IRContext ir(program, ir_module_id);

    //   celestia::lowering::LoweringContext ctx(ir, compiler, unit);

    //   celestia::lowering::Lowering lowering(ctx);

    //   lowering.lower_module_declaration(mod);
    // }
  }
};
} // namespace celestia::compiler
