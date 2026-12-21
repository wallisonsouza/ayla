#include "celestia/frontend/ast/NodeCast.hpp"
#include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
#include "celestia/middleend/lowering/Lowering.hpp"

namespace celestia::lowering {

void Lowering::lower_declaration(const ast::Declaration *node) {

  if (!node) return;

  switch (node->kind) {

  case ast::NodeKind::VariableDeclaration: lower_variable_declaration(ast::as<ast::VariableDeclaration>(node)); return;
  case ast::NodeKind::StructDeclaration: lower_struct_declaration(ast::as<ast::StructDeclaration>(node)); return;
  case ast::NodeKind::FunctionDeclaration: lower_function_declaration(ast::as<ast::FunctionDeclaration>(node)); return;
    case ast::NodeKind::ModuleDeclaration: lower_module_declaration(ast::as<ast::ModuleDeclaration>(node)); return;
  default: return;
  }
}


void Lowering::lower_function_declaration(const ast::FunctionDeclaration *node) {

  if (!node || !node->name) return;

  // The resolved function type is stored on the function's semantic symbol.
  // Reading it here also handles return types inferred by the type checker.
  const semantic::SymbolId symbol_id = context.unit.semantic.symbol(node);

  if (!symbol_id.is_valid()) return;

  const auto &symbol = context.compiler.environment().symbols.get(symbol_id);

  if (!symbol.type.is_valid()) return;

  const auto &semantic_type = context.compiler.environment().types.get(symbol.type);

  if (semantic_type.kind != semantic::TypeKind::Function) return;

  const auto &function_type = static_cast<const semantic::FunctionType &>(semantic_type);

  if (!function_type.return_type.is_valid()) return;

  const ir::StringId name = context.global().intern_string(node->name->get_str());
  const ir::TypeId return_type = lower_type(function_type.return_type);

  if (!name.is_valid() || !return_type.is_valid()) return;

  const ir::FunctionId function_id = context.ir.create_function(name, return_type);

  if (!function_id.is_valid()) return;

  // Parameter types come from the resolved semantic function type. This keeps
  // lowering independent from whether the source parameter had an annotation.
  for (size_t i = 0; i < node->parameters.size(); ++i) {

    const auto *parameter = node->parameters[i];

    if (!parameter || parameter->kind != ast::NodeKind::NamedPattern) continue;

    const auto *named = static_cast<const ast::NamedPattern *>(parameter);

    if (!named->name || i >= function_type.params.size()) continue;

    const semantic::TypeId parameter_type_id = function_type.params[i];

    if (!parameter_type_id.is_valid()) continue;

    const ir::TypeId parameter_type = lower_type(parameter_type_id);

    if (!parameter_type.is_valid()) continue;

    const ir::StringId parameter_name = context.global().intern_string(named->name->str);

    if (!parameter_name.is_valid()) continue;

    const ir::ValueId value = context.ir.create_value(parameter_type);

    if (!value.is_valid()) continue;

    context.ir.add_function_parameter(function_id, parameter_name, value);
  }

  // Function bodies are not emitted yet: the current IR has no block creation
  // or instruction-emission API for associating lowered statements with a
  // function. Keep declaration/signature lowering separate from that work.
}

void Lowering::lower_module_declaration(const ast::ModuleDeclaration *node) {

  if (!node || !node->name) return;

  const auto module_name = node->name->get_str();

  const auto module_id = context.compiler.environment().modules.find(module_name);

  if (!module_id.is_valid()) return;

  // --------------------------------------------------
  // Lower imports primeiro
  // --------------------------------------------------

  // for (auto imported_id : module.imports()) {

  //   // if (!imported_id.is_valid()) continue;

  //   // auto &imported = context.compiler.environment().modules.get(imported_id);

  //   // auto *imported_unit = context.compiler.environment().units.get(imported.unit_);

  //   // if (!imported_unit) { throw std::runtime_error("module has no compilation unit: " + std::string(imported.name())); }

  //   // context.compiler.require(*imported_unit, stages::Lowering, CompilationRules::normal());
  // }

  // // --------------------------------------------------
  // // Registra imports no módulo IR atual
  // // --------------------------------------------------

  // auto &ir_module = context.module();

  // for (auto imported_id : module.imports()) {

  //   // if (!imported_id.is_valid()) continue;

  //   // auto &imported = context.compiler.environment().modules.get(imported_id);

  //   // auto *imported_unit = context.compiler.environment().units.get(imported.unit_);

  //   // if (!imported_unit) continue;

  //   // if (!imported_unit->ir_module.is_valid()) continue;

  //   // ir_module.imports.push_back(imported_unit->ir_module);
  // }

  // --------------------------------------------------
  // Declarações locais
  // --------------------------------------------------

  for (const auto *declaration : node->declarations) {

    if (!declaration) continue;

    lower_declaration(declaration);
  }
}

} // namespace celestia::lowering
