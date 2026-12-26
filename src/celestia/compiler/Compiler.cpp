
#include "celestia/compiler/Compiler.hpp"

#include <stdexcept>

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

void Compiler::require(CompilationUnit &unit, StageId target, const CompilationRules &rules) { pipeline_.require(unit, target, rules); }

void Compiler::require(CompilationUnitId id, StageId target, const CompilationRules &rules) {

  auto *unit = environment_.units.get(id);

  if (!unit) { throw std::runtime_error("Compiler: compilation unit not found"); }

  require(*unit, target, rules);
}

CompilerEnvironment &Compiler::environment() { return environment_; }

// celestia::ir::ModuleId Compiler::get_ir_module(celestia::module::ModuleId id) const {

//   if (!id.is_valid()) { return celestia::ir::ModuleId::invalid(); }

//   auto it = module_ir_map_.find(id);

//   if (it == module_ir_map_.end()) { return celestia::ir::ModuleId::invalid(); }

//   return it->second;
// }

// celestia::ir::ModuleId Compiler::create_ir_module(celestia::module::ModuleId id) {

//   if (!id.is_valid()) { return celestia::ir::ModuleId::invalid(); }

//   // Reuse an existing IR module if one was already created.
//   if (auto existing = get_ir_module(id); existing.is_valid()) { return existing; }

//   // Retrieve the semantic module.
//   const auto &semantic_module = environment_.modules.get(id);

//   // Intern its name in the IR global context.
//   auto name = ir_program_.get_global().intern_string(std::string(semantic_module.name()));

//   // Create the corresponding IR module.
//   auto ir_id = ir_program_.create_module(name);

//   if (!ir_id.is_valid()) { return celestia::ir::ModuleId::invalid(); }

//   // Register the semantic -> IR association.
//   module_ir_map_.emplace(id, ir_id);

//   return ir_id;
// }
} // namespace celestia::compiler