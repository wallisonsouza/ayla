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

void Compiler::require(CompilationUnit &unit, StageId target, const CompilationRules &rules) {

  // Primeiro, preparar o HIR da unidade principal.
  pipeline_.require(unit, StageId::HIRBuild, CompilationRules::discovery());

  // Carregar recursivamente os módulos importados.
  if (!module_loader_.load(*this, unit)) { throw std::runtime_error("Compiler: failed to load module dependencies"); }

  // TODO:
  // Executar as etapas semânticas sobre todas as unidades carregadas.
}

void Compiler::require(CompilationUnitId id, StageId target, const CompilationRules &rules) {

  auto *unit = environment_.units.get(id);

  if (!unit) { throw std::runtime_error("Compiler: compilation unit not found"); }

  require(*unit, target, rules);
}

CompilerEnvironment &Compiler::environment() { return environment_; }

} // namespace celestia::compiler