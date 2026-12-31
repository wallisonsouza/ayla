#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"

namespace celestia::semantic {

TypeId TypeChecker::check_capability(hir::CapabilityDeclaration &node) {

  const TypeId self_type = node.symbol.is_valid() ? context.get_env().types.get_or_create_generic_parameter(node.symbol) : TypeId::invalid();

  if (self_type.is_valid()) self_type_stack.push_back(self_type);
  for (const auto member : node.members) check_declaration(member);
  if (self_type.is_valid()) self_type_stack.pop_back();

  return context.get_env().builtins.void_type;
}

void TypeChecker::check_capability_types(hir::CapabilityDeclaration &node) {

  const TypeId self_type = node.symbol.is_valid() ? context.get_env().types.get_or_create_generic_parameter(node.symbol) : TypeId::invalid();

  if (self_type.is_valid()) self_type_stack.push_back(self_type);
  check_types(node.members);
  if (self_type.is_valid()) self_type_stack.pop_back();
}

} // namespace celestia::semantic
