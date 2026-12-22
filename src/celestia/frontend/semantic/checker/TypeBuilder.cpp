#include "celestia/frontend/ast/NodeCast.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::semantic {

TypeId TypeChecker::build_type(ast::Node *node) {
  assert(node);

  switch (node->kind) {

  case ast::NodeKind::FunctionDeclaration: return build_function_type(ast::as<ast::FunctionDeclaration>(node));

  case ast::NodeKind::StructDeclaration:
    return build_struct_type(ast::as<ast::StructDeclaration>(node));

    //   case ast::NodeKind::EnumDeclaration: return build_enum_type(ast::as<ast::EnumDeclaration>(node));

    //   case ast::NodeKind::GenericDeclaration: return build_generic_type(ast::as<ast::GenericDeclaration>(node));

  default: error(node, "node cannot build a type"); return TypeId::invalid();
  }
}

TypeId TypeChecker::build_function_type(ast::FunctionDeclaration *node) {
  assert(node);

  auto &semantic = context.unit.semantic;
  auto &env = context.get_env();

  const SymbolId symbol_id = semantic.symbol(node);
  if (!symbol_id.is_valid()) {
    internal_error("function declaration has no associated symbol");
  }

  const TypeId function_type_id = env.types.get_or_create(symbol_id, TypeKind::Function);
  if (!function_type_id.is_valid()) {
    internal_error("failed to create function type");
  }

  auto &type = env.types.get(function_type_id);
  if (type.kind != TypeKind::Function) {
    internal_error("function symbol is associated with a non-function type");
  }

  auto &function_type = static_cast<FunctionType &>(type);
  if (!build_function_parameters(node, function_type)) return TypeId::invalid();
  if (!build_function_return_type(node, function_type)) return TypeId::invalid();

  env.symbols.get(symbol_id).type = function_type_id;
  return function_type_id;
}

bool TypeChecker::build_function_parameters(ast::FunctionDeclaration *node,
                                            FunctionType &function_type) {
  assert(node);

  auto &semantic = context.unit.semantic;
  function_type.params.clear();

  for (auto *parameter : node->parameters) {
    if (!parameter) {
      internal_error("null parameter in function declaration");
    }

    const TypeId parameter_type = resolve_pattern_type(parameter);
    if (!parameter_type.is_valid()) {
      checker::diagnostics::report_invalid_type(
          context, parameter->slice, "could not resolve parameter type");
      return false;
    }

    function_type.params.push_back(parameter_type);
    semantic.set_type(parameter, parameter_type);
  }

  return true;
}

bool TypeChecker::build_function_return_type(ast::FunctionDeclaration *node,
                                             FunctionType &function_type) {
  assert(node);

  if (!node->return_type) {
    function_type.return_type = TypeId::invalid();
    function_type.return_state = ReturnTypeState::Pending;
    return true;
  }

  const TypeId return_type = resolve_type(node->return_type);
  if (!return_type.is_valid()) {
    checker::diagnostics::report_invalid_type(
        context, node->return_type->slice, "could not resolve function return type");
    return false;
  }

  function_type.return_type = return_type;
  function_type.return_state = ReturnTypeState::Explicit;
  return true;
}

} // namespace celestia::semantic