#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::semantic {

TypeId TypeChecker::build_function_type(ast::FunctionDeclaration *node) {
  assert(node);

  auto &semantic = context.unit.semantic;

  SymbolId symbol_id = semantic.symbol(node);

  if (!symbol_id.is_valid()) {
    error(node, "function has invalid SymbolId");
    return TypeId::invalid();
  }

  TypeId function_type_id = context.get_env().types.get_or_create(symbol_id, TypeKind::Function);

  if (!function_type_id.is_valid()) {
    error(node, "could not create function type");
    return TypeId::invalid();
  }

  auto &type = context.get_env().types.get(function_type_id);
  auto &function_type = static_cast<FunctionType &>(type);

  if (!build_function_parameters(node, function_type)) return TypeId::invalid();

  if (!build_function_return_type(node, function_type)) return TypeId::invalid();

  auto &symbol = context.get_env().symbols.get(symbol_id);
  symbol.type = function_type_id;

  return function_type_id;
}

bool TypeChecker::build_function_parameters(ast::FunctionDeclaration *node, FunctionType &function_type) {
  assert(node);

  auto &semantic = context.unit.semantic;

  function_type.params.clear();

  for (auto *parameter : node->parameters) {
    if (!parameter) continue;

    TypeId parameter_type = resolve_pattern_type(parameter);

    if (!parameter_type.is_valid()) {
      error(parameter, "invalid parameter type");
      return false;
    }

    function_type.params.push_back(parameter_type);
    semantic.set_type(parameter, parameter_type);
  }

  return true;
}

bool TypeChecker::build_function_return_type(ast::FunctionDeclaration *node, FunctionType &function_type) {
  assert(node);

  if (!node->return_type) {
    function_type.return_type = TypeId::invalid();
    function_type.return_state = ReturnTypeState::Pending;
    return true;
  }

  TypeId return_type = resolve_type(node->return_type);

  if (!return_type.is_valid()) {
    error(node->return_type, "invalid function return type");
    return false;
  }

  function_type.return_type = return_type;
  function_type.return_state = ReturnTypeState::Explicit;

  return true;
}

} // namespace celestia::semantic