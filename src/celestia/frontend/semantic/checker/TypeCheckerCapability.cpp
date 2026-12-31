#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"

namespace celestia::semantic {

TypeId TypeChecker::check_capability(hir::CapabilityDeclaration &node) {
  // A capability receiver is an abstract Self type, identified by the
  // capability symbol so every member signature shares the same type.
  const TypeId self_type = node.symbol.is_valid()
      ? context.get_env().types.get_or_create_generic_parameter(node.symbol)
      : TypeId::invalid();

  if (self_type.is_valid()) self_type_stack.push_back(self_type);
  for (const auto member : node.members) check_declaration(member);
  if (self_type.is_valid()) self_type_stack.pop_back();

  return context.get_env().builtins.void_type;
}

void TypeChecker::check_capability_types(hir::CapabilityDeclaration &node) {
  // Capability member signatures are checked with the abstract Self type.
  const TypeId self_type = node.symbol.is_valid()
      ? context.get_env().types.get_or_create_generic_parameter(node.symbol)
      : TypeId::invalid();

  if (self_type.is_valid()) self_type_stack.push_back(self_type);
  check_types(node.members);
  if (self_type.is_valid()) self_type_stack.pop_back();
}

} // namespace celestia::semantic
