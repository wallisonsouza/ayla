#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include <iostream>

namespace celestia::semantic {

TypeId TypeChecker::check_return_statement(ast::ReturnStatement *node) {
  std::cout << "\n========== CHECK RETURN ==========\n";

  if (!node) {
    std::cout << "[Return] ERROR: node is null\n";
    return TypeId::invalid();
  }

  std::cout << "[Return] Has value: " << (node->value != nullptr) << '\n';

  auto func = current_function();

  std::cout << "[Return] Current function valid: " << func.is_valid() << '\n';

  if (!func.is_valid()) {
    std::cout << "[Return] ERROR: outside function\n";
    error(node, "return outside function");
    return TypeId::invalid();
  }

  auto &types = context.get_env().types;
  auto &type = types.get(func);

  std::cout << "[Return] Function TypeId: " << func.index() << '\n';
  std::cout << "[Return] Function TypeKind: " << static_cast<int>(type.kind) << '\n';

  if (type.kind != TypeKind::Function) {
    std::cout << "[Return] ERROR: current type is not Function\n";
    error(node, "current type is not a function");
    return TypeId::invalid();
  }

  auto &function_type = static_cast<FunctionType &>(type);

  std::cout << "[Return] Return state: " << static_cast<int>(function_type.return_state) << '\n';

  std::cout << "[Return] Current return TypeId valid: " << function_type.return_type.is_valid() << '\n';

  const auto &builtins = context.get_env().builtins;

  const TypeId void_type = builtins.void_type;
  const TypeId never_type = builtins.never_type;

  std::cout << "[Return] Void TypeId valid: " << void_type.is_valid() << '\n';

  std::cout << "[Return] Never TypeId valid: " << never_type.is_valid() << '\n';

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
    std::cout << "[Return] Inferring function return type...\n";

    function_type.return_type = actual;
    function_type.return_state = ReturnTypeState::Inferred;

    std::cout << "[Return] Inferred return type: " << types.get(actual).to_string() << '\n';

    std::cout << "[Return] Returning Never\n";
    return never_type;
  }

  std::cout << "[Return] Checking existing return type...\n";

  if (type_system.is_same_type(function_type.return_type, void_type) && node->value) {
    std::cout << "[Return] ERROR: void function returning value\n";
    error(node, "void function cannot return a value");
    return TypeId::invalid();
  }

  const bool assignable = type_system.is_assignable(function_type.return_type, actual);

  std::cout << "[Return] Expected: " << types.get(function_type.return_type).to_string() << '\n';

  std::cout << "[Return] Actual: " << types.get(actual).to_string() << '\n';

  std::cout << "[Return] Assignable: " << assignable << '\n';

  if (!assignable) {
    std::cout << "[Return] ERROR: incompatible return type\n";
    error(node, "return type is not assignable to function return type");
    return TypeId::invalid();
  }

  std::cout << "[Return] Returning Never\n";
  std::cout << "========== END CHECK RETURN ==========\n";

  return never_type;
}

} // namespace celestia::semantic