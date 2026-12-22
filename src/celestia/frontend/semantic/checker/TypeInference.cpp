#include "celestia/frontend/ast/NodeCast.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"

namespace celestia::semantic {

TypeId TypeChecker::infer(ast::Node *node) {
  assert(node);

  TypeId type = TypeId::invalid();

  switch (node->kind) {

  case ast::NodeKind::NumberLiteral: type = infer_number_literal(ast::as<ast::NumberLiteral>(node)); break;

  case ast::NodeKind::StringLiteral: type = infer_string_literal(ast::as<ast::StringLiteral>(node)); break;

  case ast::NodeKind::BooleanLiteral: type = infer_boolean_literal(ast::as<ast::BoolLiteral>(node)); break;

  case ast::NodeKind::ArrayLiteral: type = infer_array_literal(ast::as<ast::ArrayLiteral>(node)); break;

  case ast::NodeKind::StructLiteral: type = infer_struct_literal(ast::as<ast::StructLiteral>(node)); break;

  case ast::NodeKind::IfExpression: type = infer_if_expression(ast::as<ast::IfExpression>(node)); break;

  case ast::NodeKind::WhileExpression: type = infer_while_expression(ast::as<ast::WhileExpression>(node)); break;

  case ast::NodeKind::BinaryExpression: type = infer_binary_expression(ast::as<ast::BinaryExpression>(node)); break;

  case ast::NodeKind::IdentifierExpression: type = infer_identifier_expression(ast::as<ast::IdentifierExpressionNode>(node)); break;

  case ast::NodeKind::BlockExpression: type = infer_block_expression(ast::as<ast::BlockExpression>(node)); break;

  default: std::cerr << "unsupported expression inference: " << ast::node_kind_name(node->kind) << '\n'; break;
  }

  if (type.is_valid()) context.unit.semantic.set_type(node, type);

  return type;
}

TypeId TypeChecker::infer_identifier_expression(
    ast::IdentifierExpressionNode *node) {

  assert(node);

  std::cout << "\n========== INFER IDENTIFIER ==========\n";

  std::cout << "[Identifier] Name: "
            << (node->name ? node->name->get_str() : "<null>")
            << '\n';

  std::cout << "[Identifier] Node address: "
            << static_cast<const void *>(node) << '\n';

  // Recupera o símbolo associado pelo Resolver.
  SymbolId symbol_id = context.unit.semantic.symbol(node);

  std::cout << "[Identifier] Symbol valid: "
            << symbol_id.is_valid() << '\n';

  if (!symbol_id.is_valid()) {
    std::cout << "[Identifier] FAILED: no SymbolId associated\n";
    std::cout << "========== END INFER IDENTIFIER ==========\n";
    return TypeId::invalid();
  }

  std::cout << "[Identifier] Symbol index: "
            << symbol_id.index() << '\n';

  auto &symbol = context.get_env().symbols.get(symbol_id);

  std::cout << "[Identifier] Symbol name: "
            << symbol.name << '\n';

  std::cout << "[Identifier] Symbol TypeId valid: "
            << symbol.type.is_valid() << '\n';

  if (!symbol.type.is_valid()) {
    std::cout << "[Identifier] FAILED: symbol has no type\n";
    std::cout << "========== END INFER IDENTIFIER ==========\n";
    return TypeId::invalid();
  }

  auto &type = context.get_env().types.get(symbol.type);

  std::cout << "[Identifier] TypeId: "
            << symbol.type.index() << '\n';

  std::cout << "[Identifier] TypeKind: "
            << static_cast<int>(type.kind) << '\n';

  std::cout << "[Identifier] Type: "
            << type.to_string() << '\n';

  std::cout << "========== END INFER IDENTIFIER ==========\n";

  return symbol.type;
}
// TypeId TypeChecker::infer_identifier_expression(ast::IdentifierExpressionNode *node) {
//   assert(node);

//   SymbolId symbol = context.unit.semantic.symbol(node);

//   if (!symbol.is_valid()) return TypeId::invalid();

//   auto s = context.get_env().symbols.get(symbol);

//   return s.type;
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



TypeId TypeChecker::infer_binary_expression(ast::BinaryExpression *node) {
  assert(node);
  assert(node->lhs);
  assert(node->rhs);

  auto &types = context.get_env().types;

  std::cout << "\n========== INFER BINARY ==========\n";

  std::cout << "[Binary] Operation: " << static_cast<int>(node->operation) << '\n';

  std::cout << "[Binary] LHS NodeKind: " << ast::node_kind_name(node->lhs->kind) << '\n';

  std::cout << "[Binary] RHS NodeKind: " << ast::node_kind_name(node->rhs->kind) << '\n';

  // Infer LHS
  std::cout << "[Binary] Inferring LHS...\n";

  TypeId lhs_type = infer(node->lhs);

  std::cout << "[Binary] LHS valid: " << lhs_type.is_valid() << '\n';

  if (!lhs_type.is_valid()) {
    std::cout << "[Binary] FAILED: LHS inference\n";
    return TypeId::invalid();
  }

  std::cout << "[Binary] LHS type: " << types.get(lhs_type).to_string() << '\n';

  // Infer RHS
  std::cout << "[Binary] Inferring RHS...\n";

  TypeId rhs_type = infer(node->rhs);

  std::cout << "[Binary] RHS valid: " << rhs_type.is_valid() << '\n';

  if (!rhs_type.is_valid()) {
    std::cout << "[Binary] FAILED: RHS inference\n";
    return TypeId::invalid();
  }

  std::cout << "[Binary] RHS type: " << types.get(rhs_type).to_string() << '\n';

  // Resolve operation result
  std::cout << "[Binary] Resolving operation result...\n";

  TypeId result = type_system.binary_result_type(node->operation, lhs_type, rhs_type);

  std::cout << "[Binary] Result valid: " << result.is_valid() << '\n';

  if (result.is_valid()) {
    std::cout << "[Binary] Result type: " << types.get(result).to_string() << '\n';
  } else {
    std::cout << "[Binary] FAILED: binary_result_type()\n";
  }

  std::cout << "========== END INFER BINARY ==========\n";

  return result;
}
TypeId TypeChecker::infer_block_expression(ast::BlockExpression *node) {

  assert(node);

  if (!node->value) return context.get_env().builtins.void_type;

  return infer(node->value);
}

TypeId TypeChecker::infer_if_expression(ast::IfExpression *node) {
  assert(node);
  assert(node->condition);
  assert(node->then_block);

  const TypeId bool_type = context.get_env().builtins.bool_type;
  const TypeId void_type = context.get_env().builtins.void_type;

  TypeId condition_type = infer(node->condition);

  if (!condition_type.is_valid()) return TypeId::invalid();

  if (!type_system.is_same_type(condition_type, bool_type)) return TypeId::invalid();

  TypeId then_type = infer(node->then_block);

  if (!then_type.is_valid()) return TypeId::invalid();

  if (!node->else_block) {
    if (!type_system.is_same_type(then_type, void_type)) return TypeId::invalid();

    return void_type;
  }

  TypeId else_type = infer(node->else_block);

  if (!else_type.is_valid()) return TypeId::invalid();

  return type_system.common_type(then_type, else_type);
}

TypeId TypeChecker::infer_while_expression(ast::WhileExpression *node) {
  assert(node);
  assert(node->condition);
  assert(node->body);

  const TypeId bool_type = context.get_env().builtins.bool_type;

  TypeId condition_type = infer(node->condition);

  if (!condition_type.is_valid()) return TypeId::invalid();

  if (!type_system.is_same_type(condition_type, bool_type)) return TypeId::invalid();

  TypeId body_type = infer(node->body);

  if (!body_type.is_valid()) return TypeId::invalid();

  return context.get_env().builtins.void_type;
}

TypeId TypeChecker::infer_number_literal(ast::NumberLiteral *node) {
  assert(node);
  return context.get_env().builtins.int_type;
}

TypeId TypeChecker::infer_string_literal(ast::StringLiteral *node) {
  assert(node);
  return context.get_env().builtins.string_type;
}

TypeId TypeChecker::infer_boolean_literal(ast::BoolLiteral *node) {
  assert(node);
  return context.get_env().builtins.bool_type;
}

TypeId TypeChecker::infer_array_literal(ast::ArrayLiteral *node) {
  assert(node);

  if (node->elements.empty()) return TypeId::invalid();

  TypeId element_type = infer(node->elements[0]);

  if (!element_type.is_valid()) return TypeId::invalid();

  for (size_t i = 1; i < node->elements.size(); ++i) {
    TypeId type = infer(node->elements[i]);

    if (!type.is_valid()) return TypeId::invalid();

    if (!type_system.is_assignable(element_type, type)) return TypeId::invalid();
  }

  return context.get_env().types.get_or_create_generic_instance(context.get_env().constructors.array_constructor, {element_type});
}

TypeId TypeChecker::infer_struct_literal(ast::StructLiteral *node) {
  assert(node);

  if (!node->type) return TypeId::invalid();

  return resolve_type(node->type);
}

} // namespace celestia::semantic