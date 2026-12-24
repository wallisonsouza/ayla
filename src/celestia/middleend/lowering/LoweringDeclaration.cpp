// #include "celestia/frontend/ast/NodeCast.hpp"
// #include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
// #include "celestia/middleend/lowering/Lowering.hpp"
// #include <stdexcept>

// namespace celestia::lowering {

// void Lowering::lower_declaration(const ast::Declaration *node) {

//   if (!node) return;

//   switch (node->kind) {

//   case ast::NodeKind::VariableDeclaration: lower_variable_declaration(ast::as<ast::VariableDeclaration>(node)); return;
//   case ast::NodeKind::StructDeclaration: lower_struct_declaration(ast::as<ast::StructDeclaration>(node)); return;
//   case ast::NodeKind::FunctionDeclaration: lower_function_declaration(ast::as<ast::FunctionDeclaration>(node)); return;
//   case ast::NodeKind::ModuleDeclaration: lower_module_declaration(ast::as<ast::ModuleDeclaration>(node)); return;
//   default: return;
//   }
// }


// void Lowering::lower_module_declaration(const ast::ModuleDeclaration *node) {

//   if (!node || !node->name) return;

//   const auto module_id = context.compiler.environment().modules.find(node->name->get_str());

//   if (!module_id.is_valid()) return;

//   // --------------------------------------------------
//   // Lower imports primeiro
//   // --------------------------------------------------

//   // for (auto imported_id : module.imports()) {

//   //   // if (!imported_id.is_valid()) continue;

//   //   // auto &imported = context.compiler.environment().modules.get(imported_id);

//   //   // auto *imported_unit = context.compiler.environment().units.get(imported.unit_);

//   //   // if (!imported_unit) { throw std::runtime_error("module has no compilation unit: " + std::string(imported.name())); }

//   //   // context.compiler.require(*imported_unit, stages::Lowering, CompilationRules::normal());
//   // }

//   // // --------------------------------------------------
//   // // Registra imports no módulo IR atual
//   // // --------------------------------------------------

//   // auto &ir_module = context.module();

//   // for (auto imported_id : module.imports()) {

//   //   // if (!imported_id.is_valid()) continue;

//   //   // auto &imported = context.compiler.environment().modules.get(imported_id);

//   //   // auto *imported_unit = context.compiler.environment().units.get(imported.unit_);

//   //   // if (!imported_unit) continue;

//   //   // if (!imported_unit->ir_module.is_valid()) continue;

//   //   // ir_module.imports.push_back(imported_unit->ir_module);
//   // }

//   // --------------------------------------------------
//   // Declarações locais
//   // --------------------------------------------------

//   for (const auto *declaration : node->declarations) {

//     if (!declaration) continue;

//     lower_declaration(declaration);
//   }
// }

// } // namespace celestia::lowering
