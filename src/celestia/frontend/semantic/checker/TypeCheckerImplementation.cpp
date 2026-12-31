#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"

namespace celestia::semantic {

TypeId TypeChecker::check_implementation(hir::ImplementationDeclaration &node) {
  const TypeId target_type = resolve_type(node.target);

  if (target_type.is_valid()) self_type_stack.push_back(target_type);
  for (const auto member : node.members) check_declaration(member);
  if (target_type.is_valid()) self_type_stack.pop_back();

  return context.get_env().builtins.void_type;
}

bool TypeChecker::is_capability_type(TypeId id) const {
  if (!id.is_valid()) return false;

  const auto &types = context.get_env().types;
  const auto &type = types.get(id);
  if (type.kind == TypeKind::Capability) return true;
  if (type.kind == TypeKind::GenericDefinition) {
    const TypeId definition = static_cast<const GenericDeclarationType &>(type).definition;
    return definition.is_valid() && types.get(definition).kind == TypeKind::Capability;
  }
  if (type.kind == TypeKind::GenericInstance) {
    const TypeId constructor = static_cast<const GenericInstanceType &>(type).constructor;
    if (!constructor.is_valid()) return false;
    const auto &generic = types.get(constructor);
    if (generic.kind != TypeKind::GenericDefinition) return false;
    const TypeId definition = static_cast<const GenericDeclarationType &>(generic).definition;
    return definition.is_valid() && types.get(definition).kind == TypeKind::Capability;
  }
  return false;
}

void TypeChecker::check_implementation_types(hir::ImplementationDeclaration &node) {
  const TypeId target_type = resolve_type(node.target);
  if (node.capability.is_valid()) {
    const TypeId capability_type = resolve_type(node.capability);
    if (capability_type.is_valid() && !is_capability_type(capability_type)) {
      diagnostics::report_invalid_type(context, node.info.slice, "implementation constraint must refer to a capability");
    }
  }

  if (target_type.is_valid()) self_type_stack.push_back(target_type);
  check_types(node.members);
  if (target_type.is_valid()) self_type_stack.pop_back();
}

} // namespace celestia::semantic
