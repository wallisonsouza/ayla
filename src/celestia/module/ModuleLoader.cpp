#include "celestia/module/ModuleLoader.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/middleend/hir/HirNode.hpp"

namespace celestia::module {

bool ModuleLoader::load(compiler::Compiler &compiler, compiler::CompilationUnit &root) {

  loaded_files_.clear();
  loading_files_.clear();

  return load_unit(compiler, root);
}

bool ModuleLoader::load_unit(compiler::Compiler &compiler, compiler::CompilationUnit &unit) {

  if (!unit.hir) return false;

  auto &env = compiler.environment();

  for (const auto module_id : unit.hir->root_modules) {

    if (!module_id.is_valid()) continue;

    auto id = unit.hir->declarations.get(module_id);

    auto *module = std::get_if<hir::ModuleDeclaration>(&id);

    if (!module) continue;

    for (const auto declaration_id : module->declarations) {

      if (!declaration_id.is_valid()) continue;

      auto declaration = unit.hir->declarations.get(declaration_id);

      auto *import = std::get_if<hir::ImportDeclaration>(&declaration);
      if (!import) continue;

      const auto imported_module = env.modules.find(import->name.text);

      if (!imported_module.is_valid()) { return false; }

      if (!load_module(compiler, imported_module)) { return false; }
    }
  }

  return true;
}

bool ModuleLoader::load_module(compiler::Compiler &compiler, ModuleId module_id) {

  if (!module_id.is_valid()) return false;

  const auto &providers = compiler.environment().index.files(module_id);

  if (providers.empty()) return false;

  for (const auto &file : providers) {
    if (!load_file(compiler, file)) return false;
  }

  return true;
}

bool ModuleLoader::load_file(compiler::Compiler &compiler, const std::filesystem::path &file) {

  const auto key = std::filesystem::absolute(file).lexically_normal().string();

  if (loaded_files_.contains(key)) return true;

  if (loading_files_.contains(key)) return true;

  loading_files_.insert(key);

  auto *unit = compiler.add_script(key);

  if (!unit) {
    loading_files_.erase(key);
    return false;
  }

  compiler.require(*unit, compiler::StageId::HIRBuild, compiler::CompilationRules::discovery());

  const bool success = load_unit(compiler, *unit);

  loading_files_.erase(key);

  if (!success) return false;

  loaded_files_.insert(key);

  return true;
}

} // namespace celestia::module