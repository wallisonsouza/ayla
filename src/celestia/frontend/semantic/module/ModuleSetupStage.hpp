#pragma once

#include "celestia/compiler/Stage.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/scope/Scope.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <stdexcept>
#include <string>
#include <variant>

namespace celestia::compiler {

class ModuleSetupStage final : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    if (!unit.hir) return;

    auto &env = compiler.environment();

    for (const auto declaration_id : unit.hir->root_modules) {
      if (!declaration_id.is_valid()) {
        throw std::logic_error("ModuleSetup: invalid root module declaration ID");
      }

      auto &declaration = unit.hir->declarations.get(declaration_id);
      auto *module = std::get_if<hir::ModuleDeclaration>(&declaration);

      if (!module) {
        throw std::logic_error("ModuleSetup: root declaration is not a module");
      }

      setup_module(env, *module);
    }
  }

private:
  static void setup_module(CompilerEnvironment &env, hir::ModuleDeclaration &node) {
    if (node.name.text.empty()) {
      throw std::logic_error("ModuleSetup: module declaration has an empty name");
    }

    // ModuleIndexer is responsible for registering discovered modules.
    // ModuleSetup only resolves the existing logical module.
    const auto module_id = env.modules.find(node.name.text);

    if (!module_id.is_valid()) {
      throw std::logic_error("ModuleSetup: module was not indexed: " + node.name.text);
    }

    auto scope_id = env.semantic_links.get_module_scope(module_id);

    // A module may be provided by multiple files. Reuse its existing scope.
    if (!scope_id.is_valid()) {
      const auto builtin_id = env.builtin_module;

      if (!builtin_id.is_valid()) {
        throw std::logic_error("ModuleSetup: builtin module ID is invalid");
      }

      const auto builtin_scope = env.semantic_links.get_module_scope(builtin_id);

      if (!builtin_scope.is_valid()) {
        throw std::logic_error("ModuleSetup: builtin module has no valid scope");
      }

      scope_id = env.scopes.create_scope(semantic::ScopeKind::Module, builtin_scope);

      if (!scope_id.is_valid()) {
        throw std::logic_error("ModuleSetup: failed to create module scope");
      }

      env.semantic_links.link_module_scope(module_id, scope_id);
    }

    node.module = module_id;
    node.scope = scope_id;
  }
};

} // namespace celestia::compiler
