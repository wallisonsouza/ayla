#pragma once

#include "celestia/frontend/ast/declaration/ImportDeclaration.hpp"
#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"

inline bool load_module(celestia::compiler::Compiler &compiler, const celestia::ast::ImportDeclaration *node, celestia::compiler::CompilationUnit &importer) {
  if (!node || !node->name) return false;

  auto module_id = compiler.environment().modules.find(node->name->get_str());

  if (!module_id.is_valid()) return false;

  const auto &providers = compiler.environment().index.files(module_id);

  for (const auto &file : providers) {

    auto *unit = compiler.add_script(file.string());

    if (!unit) return false;

    compiler.require(*unit, celestia::compiler::StageId::Check, celestia::compiler::CompilationRules::normal());
  }

  return true;
}