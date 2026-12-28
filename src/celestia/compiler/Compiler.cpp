#include "celestia/compiler/Compiler.hpp"

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace celestia::compiler {

Compiler::Compiler(celestia::LanguageDefinition &lang) : environment_(), pipeline_(*this) { environment_.language = lang; }

CompilationUnit *Compiler::add_script(const std::string &path) {
  auto normalized = std::filesystem::absolute(path).lexically_normal();
  const auto key = normalized.string();

  if (auto it = units_by_path_.find(key); it != units_by_path_.end()) { return environment_.units.get(it->second); }

  auto *source = environment_.sources.get_or_create(key);
  if (!source) return nullptr;

  auto id = environment_.units.create(*source);
  auto *unit = environment_.units.get(id);
  if (!unit) return nullptr;

  units_by_path_.emplace(key, id);
  return unit;
}

void Compiler::require(CompilationUnit &unit, StageId target, const CompilationRules &rules) {
  // Discovery requests must not trigger module loading. ModuleLoader uses
  // this path to prepare imported files up to HIRBuild.
  if (target == StageId::Lex || target == StageId::Parser || target == StageId::HIRBuild) {
    pipeline_.require(unit, target, rules);
    return;
  }

  // Prepare the entry unit before inspecting its imports.
  pipeline_.require(unit, StageId::HIRBuild, CompilationRules::discovery());

  // Load the complete reachable import graph. The loader records every
  // compilation unit it visits, including the entry unit.
  if (!module_loader_.load(*this, unit)) { return; }

  std::vector<CompilationUnit *> loaded_units;
  loaded_units.reserve(module_loader_.loaded_units().size());

  for (const auto id : module_loader_.loaded_units()) {
    auto *loaded = environment_.units.get(id);
    if (!loaded) { throw std::runtime_error("Compiler: loaded compilation unit not found"); }
    loaded_units.push_back(loaded);
  }

  // ModuleLoader records the entry unit before recursively loading imports.
  // Type checking must visit dependencies first: their function signatures
  // populate shared symbols that callers read from the same environment.
  std::reverse(loaded_units.begin(), loaded_units.end());

  // Run each stage across all reachable units before moving to the next stage.
  pipeline_.require_all(loaded_units, target, rules);
}

void Compiler::require(CompilationUnitId id, StageId target, const CompilationRules &rules) {
  auto *unit = environment_.units.get(id);
  if (!unit) { throw std::runtime_error("Compiler: compilation unit not found"); }

  require(*unit, target, rules);
}

ir::ModuleId Compiler::get_or_create_ir_module(module::ModuleId module_id, std::string_view name) {
  if (!module_id.is_valid()) return ir::ModuleId::invalid();
  if (auto it = ir_modules_.find(module_id.index()); it != ir_modules_.end()) return it->second;
  auto string_id = ir_program_.get_global().intern_string(std::string(name));
  auto ir_id = ir_program_.create_module(string_id);
  ir_modules_.emplace(module_id.index(), ir_id);
  return ir_id;
}

void Compiler::register_ir_function(celestia::semantic::SymbolId symbol, IRFunctionReference reference) {
  if (symbol.is_valid() && reference.module.is_valid() && reference.function.is_valid())
    ir_functions_[symbol] = reference;
}

IRFunctionReference Compiler::find_ir_function(celestia::semantic::SymbolId symbol) const {
  const auto found = ir_functions_.find(symbol);
  return found == ir_functions_.end() ? IRFunctionReference{} : found->second;
}

CompilerEnvironment &Compiler::environment() { return environment_; }

} // namespace celestia::compiler
