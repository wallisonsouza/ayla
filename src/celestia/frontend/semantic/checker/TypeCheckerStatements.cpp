#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::semantic {

TypeId TypeChecker::check_return_statement(ast::ReturnStatement *node) {
  if (!node) return TypeId::invalid();

  auto func = current_function();

  if (!func.is_valid()) {
    error(node, "return outside function");
    return TypeId::invalid();
  }

  auto &types = context.get_env().types;
  auto &type = types.get(func);

  if (type.kind != TypeKind::Function) {
    error(node, "current type is not a function");
    return TypeId::invalid();
  }

  auto &function_type = static_cast<FunctionType &>(type);

  const auto &builtins = context.get_env().builtins;
  const TypeId void_type = builtins.void_type;
  const TypeId never_type = builtins.never_type;

  TypeId actual = void_type;

  if (node->value) {
    actual = infer(node->value);

    if (!actual.is_valid()) {
      error(node, "return expression has no type");
      return TypeId::invalid();
    }
  }

  if (function_type.return_state == ReturnTypeState::Pending) {
    function_type.return_type = actual;
    function_type.return_state = ReturnTypeState::Inferred;
    return never_type;
  }

  if (type_system.is_same_type(function_type.return_type, void_type) && node->value) {
    error(node, "void function cannot return a value");
    return TypeId::invalid();
  }

  if (!type_system.is_assignable(function_type.return_type, actual)) {
    error(node, "return type is not assignable to function return type");
    return TypeId::invalid();
  }

  return never_type;
}

} // namespace celestia::semantic
