#pragma once

#include "celestia/compiler/CompilationPipeline.hpp"
#include "celestia/compiler/CompilationRules.hpp"
#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/language/LanguageDefinition.hpp"
#include "celestia/middleend/ir/IRProgram.hpp"
#include <unordered_map>

namespace celestia::compiler {
class Compiler {
public:
  explicit Compiler(celestia::LanguageDefinition &lang);

  CompilationUnit *add_script(const std::string &path);

  void require(CompilationUnit &unit, StageId target, const CompilationRules &rules);

  void require(celestia::compiler::CompilationUnitId id, StageId target, const CompilationRules &rules);

  CompilerEnvironment &environment();

  celestia::ir::IRProgram &ir_program() { return ir_program_; }

  // celestia::ir::ModuleId get_ir_module(celestia::semantic::ModuleId id) const;

  // celestia::ir::ModuleId create_ir_module(celestia::semantic::ModuleId id);

private:
  CompilerEnvironment environment_;
  CompilationPipeline pipeline_;

  celestia::ir::IRProgram ir_program_;

  // std::unordered_map<celestia::semantic::ModuleId, celestia::ir::ModuleId> module_ir_map_;

  std::unordered_map<std::string, celestia::compiler::CompilationUnitId> units_by_path_;
};

} // namespace celestia::compiler
