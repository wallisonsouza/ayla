#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/frontend/semantic/resolver/Trace.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
namespace celestia::semantic {

void TypeChecker::check_return_statement(ast::ReturnStatement *node) {

  if (!node) return;

  auto &semantic = context.unit.semantic;

  // ------------------------------------------------
  // Verifica se estamos dentro de uma função
  // ------------------------------------------------

  if (!current_function.is_valid()) {
    error(node, "return outside function");
    return;
  }

  // ------------------------------------------------
  // Obtém FunctionType
  // ------------------------------------------------

  auto &type = context.get_env().types.get(current_function);

  if (type.kind != TypeKind::Function) {
    error(node, "current type is not a function");
    return;
  }

  auto &function_type = static_cast<FunctionType &>(type);

  TypeId expected = function_type.return_type;

  if (!expected.is_valid()) {
    error(node, "function has no return type");
    return;
  }

  // ------------------------------------------------
  // return;
  // ------------------------------------------------

  if (!node->value) {

    // Se não tem valor, precisa ser void.
    const auto &expected_type = context.get_env().types.get(expected);

    if (expected_type.kind != TypeKind::Primitive) {
      error(node, "return without value requires void");
      return;
    }

    const auto &primitive = static_cast<const PrimitiveType &>(expected_type);

    if (primitive.primitive != PrimitiveKind::Void) {
      error(node, "return requires a value");
      return;
    }

    return;
  }

  // ------------------------------------------------
  // return value;
  // ------------------------------------------------

  check(node->value);

  TypeId actual = semantic.type(node->value);

  if (!actual.is_valid()) {
    error(node, "return expression has no type");
    return;
  }

  // ------------------------------------------------
  // void não pode receber valor
  // ------------------------------------------------

  const auto &expected_type = context.get_env().types.get(expected);

  if (expected_type.kind == TypeKind::Primitive) {

    const auto &primitive = static_cast<const PrimitiveType &>(expected_type);

    if (primitive.primitive == PrimitiveKind::Void) {
      error(node, "void function cannot return a value");
      return;
    }
  }

  // ------------------------------------------------
  // Compatibilidade
  // ------------------------------------------------

  debug::Trace::log(debug::Category::TypeChecker, "return expected = {}", context.get_env().types.get(expected).to_string());

  debug::Trace::log(debug::Category::TypeChecker, "return actual = {}", context.get_env().types.get(actual).to_string());

  if (!type_system.is_assignable(expected, actual)) {

    error(node, "return type is not assignable "
                "to function return type");

    return;
  }
}

} // namespace celestia::semantic