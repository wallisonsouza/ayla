#pragma once

#include "celestia/compiler/CompilationPipeline.hpp"
#include "celestia/compiler/CompilationRules.hpp"
#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/CompilerEnvironment.hpp"

#include "celestia/frontend/language/LanguageDefinition.hpp"
#include "celestia/middleend/ir/IRProgram.hpp"
#include "celestia/module/ModuleLoader.hpp"
#include <unordered_map>
#include <string_view>
#include <string>
#include <vector>
#include <utility>

namespace celestia::compiler {
struct IRFunctionReference {
  celestia::ir::ModuleId module = celestia::ir::ModuleId::invalid();
  celestia::ir::FunctionId function = celestia::ir::FunctionId::invalid();
};

class Compiler {
public:
  explicit Compiler(celestia::LanguageDefinition &lang);

  CompilationUnit *add_script(const std::string &path);

  void require(CompilationUnit &unit, StageId target, const CompilationRules &rules);

  void require(celestia::compiler::CompilationUnitId id, StageId target, const CompilationRules &rules);

  CompilerEnvironment &environment();

  celestia::ir::IRProgram &ir_program() { return ir_program_; }

  celestia::ir::ModuleId get_or_create_ir_module(celestia::module::ModuleId module, std::string_view name);
  void register_ir_function(celestia::semantic::SymbolId symbol, IRFunctionReference reference);
  IRFunctionReference find_ir_function(celestia::semantic::SymbolId symbol) const;

  void set_ir_verification_errors(std::vector<std::string> errors) {
    ir_verification_errors_ = std::move(errors);
  }
  const std::vector<std::string> &ir_verification_errors() const {
    return ir_verification_errors_;
  }
  bool c_transpilation_done() const { return c_transpilation_done_; }
  void mark_c_transpilation_done() { c_transpilation_done_ = true; }

private:
  CompilerEnvironment environment_;
  CompilationPipeline pipeline_;

  celestia::ir::IRProgram ir_program_;
  std::unordered_map<uint32_t, celestia::ir::ModuleId> ir_modules_;
  std::unordered_map<celestia::semantic::SymbolId, IRFunctionReference> ir_functions_;
  std::vector<std::string> ir_verification_errors_;
  bool c_transpilation_done_ = false;

  celestia::module::ModuleLoader module_loader_;

  std::unordered_map<std::string, celestia::compiler::CompilationUnitId> units_by_path_;
};

} // namespace celestia::compiler
