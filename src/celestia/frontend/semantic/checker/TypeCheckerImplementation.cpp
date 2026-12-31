#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"

namespace celestia::semantic {

TypeId TypeChecker::check_implementation(hir::ImplementationDeclaration &node) {
  const TypeId target_type = resolve_type(node.target);
  if (node.capability.is_valid()) resolve_type(node.capability);

  if (target_type.is_valid()) self_type_stack.push_back(target_type);
  for (const auto member : node.members) check_declaration(member);
  if (target_type.is_valid()) self_type_stack.pop_back();

  return context.get_env().builtins.void_type;
}

void TypeChecker::check_implementation_types(hir::ImplementationDeclaration &node) {
  const TypeId target_type = resolve_type(node.target);
  if (node.capability.is_valid()) resolve_type(node.capability);

  if (target_type.is_valid()) self_type_stack.push_back(target_type);
  check_types(node.members);
  if (target_type.is_valid()) self_type_stack.pop_back();
}

} // namespace celestia::semantic
