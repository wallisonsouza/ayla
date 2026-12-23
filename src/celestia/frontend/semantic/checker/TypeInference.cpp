// #include "celestia/frontend/ast/NodeCast.hpp"
// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"
// #include "debug/Trace.hpp"

// namespace celestia::semantic {

// TypeId TypeChecker::infer(ast::Node *node) {
//   if (!node) {
//     debug::Trace::log(debug::Category::TypeChecker, "Infer: null node");
//     return TypeId::invalid();
//   }

//   debug::Trace::log(debug::Category::TypeChecker, "Inferring {}", ast::node_kind_name(node->kind));

//   TypeId type = [&]() -> TypeId {
//     switch (node->kind) {
//     case ast::NodeKind::NumberLiteral: return infer_number_literal(ast::as<ast::NumberLiteral>(node));
//     case ast::NodeKind::StringLiteral: return infer_string_literal(ast::as<ast::StringLiteral>(node));
//     case ast::NodeKind::BooleanLiteral: return infer_boolean_literal(ast::as<ast::BoolLiteral>(node));
//     case ast::NodeKind::ArrayLiteral: return infer_array_literal(ast::as<ast::ArrayLiteral>(node));
//     case ast::NodeKind::StructLiteral: return infer_struct_literal(ast::as<ast::StructLiteral>(node));
//     case ast::NodeKind::IfExpression: return infer_if_expression(ast::as<ast::IfExpression>(node));
//     case ast::NodeKind::WhileExpression: return infer_while_expression(ast::as<ast::WhileExpression>(node));
//     case ast::NodeKind::BinaryExpression: return infer_binary_expression(ast::as<ast::BinaryExpression>(node));
//     case ast::NodeKind::IdentifierExpression: return infer_identifier_expression(ast::as<ast::IdentifierExpressionNode>(node));
//     case ast::NodeKind::BlockExpression: return infer_block_expression(ast::as<ast::BlockExpression>(node));
//     default:
//       internal_error("unsupported expression inference: " + std::string(ast::node_kind_name(node->kind)));
//     }
//   }();

//   if (type.is_valid()) {
//     context.unit.semantic.set_type(node, type);
//     debug::Trace::log(debug::Category::TypeChecker, "Inferred {} -> {}", ast::node_kind_name(node->kind), describe_type(type));
//   } else {
//     debug::Trace::log(debug::Category::TypeChecker, "Inferred {} -> Invalid", ast::node_kind_name(node->kind));
//   }

//   return type;
// }

// TypeId TypeChecker::infer_identifier_expression(
//     ast::IdentifierExpressionNode *node) {

//   assert(node);

//   SymbolId symbol_id = context.unit.semantic.symbol(node);
//   if (!symbol_id.is_valid()) internal_error("identifier expression has no resolved symbol");

//   const auto &symbol = context.get_env().symbols.get(symbol_id);
//   return symbol.type;
// }
// TypeId TypeChecker::infer_binary_expression(ast::BinaryExpression *node) {
//   assert(node);
//   assert(node->lhs);
//   assert(node->rhs);

//   TypeId lhs_type = infer(node->lhs);
//   if (!lhs_type.is_valid()) return TypeId::invalid();

//   TypeId rhs_type = infer(node->rhs);
//   if (!rhs_type.is_valid()) return TypeId::invalid();

//   return type_system.binary_result_type(node->operation, lhs_type, rhs_type);
// }
// TypeId TypeChecker::infer_block_expression(ast::BlockExpression *node) {

//   assert(node);

//   if (!node->value) return context.get_env().builtins.void_type;

//   return infer(node->value);
// }

// TypeId TypeChecker::infer_if_expression(ast::IfExpression *node) {
//   assert(node);
//   assert(node->condition);
//   assert(node->then_block);

//   const TypeId bool_type = context.get_env().builtins.bool_type;
//   const TypeId void_type = context.get_env().builtins.void_type;

//   TypeId condition_type = infer(node->condition);

//   if (!condition_type.is_valid()) return TypeId::invalid();

//   if (!type_system.is_same_type(condition_type, bool_type)) return TypeId::invalid();

//   TypeId then_type = infer(node->then_block);

//   if (!then_type.is_valid()) return TypeId::invalid();

//   if (!node->else_block) {
//     if (!type_system.is_same_type(then_type, void_type)) return TypeId::invalid();

//     return void_type;
//   }

//   TypeId else_type = infer(node->else_block);

//   if (!else_type.is_valid()) return TypeId::invalid();

//   return type_system.common_type(then_type, else_type);
// }

// TypeId TypeChecker::infer_while_expression(ast::WhileExpression *node) {
//   assert(node);
//   assert(node->condition);
//   assert(node->body);

//   const TypeId bool_type = context.get_env().builtins.bool_type;

//   TypeId condition_type = infer(node->condition);

//   if (!condition_type.is_valid()) return TypeId::invalid();

//   if (!type_system.is_same_type(condition_type, bool_type)) return TypeId::invalid();

//   TypeId body_type = infer(node->body);

//   if (!body_type.is_valid()) return TypeId::invalid();

//   return context.get_env().builtins.void_type;
// }

// TypeId TypeChecker::infer_number_literal(ast::NumberLiteral *node) {
//   assert(node);
//   return context.get_env().builtins.int_type;
// }

// TypeId TypeChecker::infer_string_literal(ast::StringLiteral *node) {
//   assert(node);
//   return context.get_env().builtins.string_type;
// }

// TypeId TypeChecker::infer_boolean_literal(ast::BoolLiteral *node) {
//   assert(node);
//   return context.get_env().builtins.bool_type;
// }

// TypeId TypeChecker::infer_array_literal(ast::ArrayLiteral *node) {
//   assert(node);

//   if (node->elements.empty()) return TypeId::invalid();

//   TypeId element_type = infer(node->elements[0]);

//   if (!element_type.is_valid()) return TypeId::invalid();

//   for (size_t i = 1; i < node->elements.size(); ++i) {
//     TypeId type = infer(node->elements[i]);

//     if (!type.is_valid()) return TypeId::invalid();

//     if (!type_system.is_assignable(element_type, type)) return TypeId::invalid();
//   }

//   return context.get_env().types.get_or_create_generic_instance(context.get_env().constructors.array_constructor, {element_type});
// }

// TypeId TypeChecker::infer_struct_literal(ast::StructLiteral *node) {
//   assert(node);

//   if (!node->type) return TypeId::invalid();

//   return resolve_type(node->type);
// }

// } // namespace celestia::semantic