#include "celestia/module/ModuleLoader.hpp"

#include "celestia/compiler/Compiler.hpp"
#include "celestia/middleend/hir/HirNode.hpp"

#include <algorithm>

namespace celestia::module {

bool ModuleLoader::load(compiler::Compiler &compiler, compiler::CompilationUnit &root) {
  loaded_files_.clear();
  loading_files_.clear();
  loaded_units_.clear();

  if (!root.hir) return false;

  // The entry unit has already been built to HIR by Compiler.
  loaded_units_.push_back(root.id);
  return load_unit(compiler, root);
}

bool ModuleLoader::load_unit(compiler::Compiler &compiler, compiler::CompilationUnit &unit) {
  if (!unit.hir) return false;

  auto &env = compiler.environment();

  for (const auto root_module_id : unit.hir->root_modules) {
    if (!root_module_id.is_valid()) continue;

    auto &declaration = unit.hir->declarations.get(root_module_id);
    auto *module = std::get_if<hir::ModuleDeclaration>(&declaration);
    if (!module) continue;

    for (const auto declaration_id : module->declarations) {
      if (!declaration_id.is_valid()) continue;

      auto &child = unit.hir->declarations.get(declaration_id);
      auto *import = std::get_if<hir::ImportDeclaration>(&child);
      if (!import) continue;

      // Keep unresolved imports in HIR. The Resolver owns the user-facing
      // unknown-module diagnostic and must be allowed to inspect this node.
      if (import->path.empty()) continue;

      const auto imported_module = env.modules.find(import->path.get_str());
      if (!imported_module.is_valid()) continue;

      // A registry entry without source providers is also an unresolved
      // import. Leave it for the Resolver to diagnose with source location.
      if (env.index.files(imported_module).empty()) continue;

      // A module with providers that cannot actually be loaded is a loading
      // failure. Do not run semantic stages on an incomplete dependency graph.
      if (!load_module(compiler, imported_module)) return false;
    }
  }

  return true;
}

bool ModuleLoader::load_module(compiler::Compiler &compiler, ModuleId module_id) {
  if (!module_id.is_valid()) return false;

  const auto &providers = compiler.environment().index.files(module_id);
  if (providers.empty()) return false;

  // A logical module may be provided by more than one source file.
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

  // The entry file is already in loaded_units_. Avoid loading it again
  // when an import cycle reaches one of its provided modules.
  const auto already_loaded = std::find(loaded_units_.begin(), loaded_units_.end(), unit->id);
  if (already_loaded != loaded_units_.end()) {
    loading_files_.erase(key);
    loaded_files_.insert(key);
    return true;
  }

  compiler.require(*unit, compiler::StageId::HIRBuild, compiler::CompilationRules::discovery());

  // Register before recursively following imports so cycles terminate.
  loaded_units_.push_back(unit->id);
  const bool success = load_unit(compiler, *unit);

  loading_files_.erase(key);
  if (!success) return false;

  loaded_files_.insert(key);
  return true;
}

} // namespace celestia::module
