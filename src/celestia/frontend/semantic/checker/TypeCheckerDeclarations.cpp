// #include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
// #include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
// #include "celestia/frontend/ast/declaration/VariableDeclaration.hpp"
// #include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
// #include "celestia/frontend/semantic/checker/Guard.hpp"
// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"
// namespace celestia::semantic {

// TypeId TypeChecker::check_root(ast::RootNode *node) {
//   assert(node);

//   for (auto *module : node->modules) {
//     if (!module) continue;

//     if (!check(module).is_valid()) continue;
//   }

//   return context.get_env().builtins.void_type;
// }

// inline SourceSlice get_pattern_slice(ast::PatternNode *node) {

//   switch (node->kind) {

//   case celestia::ast::NodeKind::NamedPattern: {

//     auto named = static_cast<ast::NamedPattern *>(node);

//     return named->type_annotation ? named->type_annotation->slice : SourceSlice::EMPTY;
//   }

//   default: return SourceSlice::EMPTY;
//   }
// }

// TypeId TypeChecker::check_variable_declaration(ast::VariableDeclaration *node) {
//   assert(node);
//   assert(node->pattern);

//   TypeId declared_type = resolve_pattern_type(node->pattern);

//   if (!declared_type.is_valid()) {
//     if (!node->initializer) {
//       checker::diagnostics::report_cannot_infer_type(context, node->slice);
//       return TypeId::invalid();
//     }

//     declared_type = check(node->initializer, ExpectedType::none());

//     if (!declared_type.is_valid()) return TypeId::invalid();
//   } else if (node->initializer) {
//     ExpectedType expected{.type = declared_type, .node = node->pattern, .slice = get_pattern_slice(node->pattern)};

//     TypeId initializer_type = check(node->initializer, expected);

//     if (!initializer_type.is_valid()) return TypeId::invalid();
//   }

//   // Registra o tipo no AST.
//   context.unit.semantic.set_type(node->pattern, declared_type);
//   context.unit.semantic.set_type(node, declared_type);

//   // Registra o tipo no símbolo.
//   SymbolId symbol_id = context.unit.semantic.symbol(node->pattern);

//   if (!symbol_id.is_valid()) {
//     internal_error("variable declaration has no associated symbol");
//     return TypeId::invalid();
//   }

//   context.get_env().symbols.get(symbol_id).type = declared_type;

//   return context.get_env().builtins.void_type;
// }

// TypeId TypeChecker::check_module_declaration(ast::ModuleDeclaration *node) {
//   if (!node) return TypeId::invalid();

//   auto module_id = context.unit.semantic.module(node);

//   if (!module_id.is_valid()) internal_error("module declaration has no associated ModuleId");

//   auto &module = context.get_env().modules.get(module_id);

//   for (auto *declaration : node->declarations) {
//     if (!declaration) continue;

//     if (!check(declaration).is_valid()) continue;
//   }

//   module.add_state(ModuleState::Checked);

//   return context.get_env().builtins.void_type;
// }

// TypeId TypeChecker::check_import_declaration(ast::ImportDeclaration *node) {
//   if (!node) return TypeId::invalid();

//   // Futuramente valida imports aqui.

//   return context.get_env().builtins.void_type;
// }

// TypeId TypeChecker::check_module_init_declaration(ast::ModuleInitDeclaration *node) {
//   if (!node) return TypeId::invalid();

//   if (!node->body) return context.get_env().builtins.void_type;

//   TypeId body_type = check(node->body);

//   if (!body_type.is_valid()) return TypeId::invalid();

//   return context.get_env().builtins.void_type;
// }

// TypeId TypeChecker::check_struct_declaration(ast::StructDeclaration *node) {
//   if (!node) return TypeId::invalid();

//   TypeId type = build_type(node);

//   if (!type.is_valid()) return TypeId::invalid();

//   return context.get_env().builtins.void_type;
// }

// TypeId TypeChecker::check_function_declaration(ast::FunctionDeclaration *node) {
//   assert(node);

//   TypeId function_type_id = build_type(node);

//   if (!function_type_id.is_valid()) return TypeId::invalid();

//   auto &types = context.get_env().types;
//   auto &function_type_base = types.get(function_type_id);
//   if (function_type_base.kind != TypeKind::Function) internal_error("function declaration resolved to a non-function type");
//   auto &function_type = static_cast<FunctionType &>(function_type_base);

//   StackGuard guard(function_stack, function_type_id);

//   if (node->body) {
//     TypeId body_type = check(node->body);

//     if (!body_type.is_valid()) return TypeId::invalid();
//   }

//   // Nenhum return foi encontrado.
//   if (function_type.return_state == ReturnTypeState::Pending) {
//     function_type.return_type = context.get_env().builtins.void_type;

//     function_type.return_state = ReturnTypeState::Inferred;
//   }

//   return function_type_id;
// }

// } // namespace celestia::semantic