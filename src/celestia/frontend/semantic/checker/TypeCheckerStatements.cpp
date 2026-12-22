#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::semantic {

TypeId TypeChecker::check_return_statement(ast::ReturnStatement *node) {
  if (!node) {
    std::cout << "[Return] ERROR: node is null\n";
    return TypeId::invalid();
  }

  std::cout << "[Return] Has value: " << (node->value != nullptr) << '\n';

  auto func = current_function();

  std::cout << "[Return] Current function valid: " << func.is_valid() << '\n';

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

  TypeId actual = void_type;

  if (node->value) {
    std::cout << "[Return] Expression NodeKind: " << static_cast<int>(node->value->kind) << '\n';

    std::cout << "[Return] Calling infer()...\n";

    actual = infer(node->value);

    std::cout << "[Return] infer() finished\n";

    std::cout << "[Return] Actual TypeId valid: " << actual.is_valid() << '\n';

    if (actual.is_valid()) {
      std::cout << "[Return] Actual TypeId: " << actual.index() << '\n';

      std::cout << "[Return] Actual type: " << types.get(actual).to_string() << '\n';
    } else {
      std::cout << "[Return] ERROR: infer() returned invalid TypeId\n";
      error(node, "return expression has no type");
      return TypeId::invalid();
    }
  }

  if (function_type.return_state == ReturnTypeState::Pending) {
    function_type.return_type = actual;
    function_type.return_state = ReturnTypeState::Inferred;

    std::cout << "[Return] Inferred return type: " << types.get(actual).to_string() << '\n';

    std::cout << "[Return] Returning Never\n";
    return never_type;
  }

  if (type_system.is_same_type(function_type.return_type, void_type) && node->value) {
    error(node, "void function cannot return a value");
    return TypeId::invalid();
  }

  const bool assignable = type_system.is_assignable(function_type.return_type, actual);

  if (!assignable) {
    error(node, "return type is not assignable to function return type");
    return TypeId::invalid();
  }

  return never_type;
}

} // namespace celestia::semantic