#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/types/type.hpp"

#include <functional>
#include <type_traits>

namespace celestia::semantic {

TypeId TypeChecker::check_implementation(hir::ImplementationDeclaration &node) {
  const TypeId target_type = resolve_type(node.target);

  if (target_type.is_valid()) self_type_stack.push_back(target_type);
  for (const auto member : node.members) check_declaration(member);
  if (target_type.is_valid()) self_type_stack.pop_back();

  // Run conformance after declaration/type checking has populated method
  // signatures and receiver patterns with their final semantic information.
  if (node.capability.is_valid()) check_implementation_conformance(node);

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

void TypeChecker::check_implementation_conformance(hir::ImplementationDeclaration &node) {
  if (!node.capability.is_valid()) return;

  const SymbolId capability_symbol = std::visit(
      [](const auto &type_node) -> SymbolId {
        using T = std::decay_t<decltype(type_node)>;
        if constexpr (std::is_same_v<T, hir::NamedType> ||
                      std::is_same_v<T, hir::GenericType>)
          return type_node.symbol;
        return SymbolId::invalid();
      },
      hir_.types.get(node.capability));

  const std::string capability_name = std::visit(
      [](const auto &type_node) -> std::string {
        using T = std::decay_t<decltype(type_node)>;
        if constexpr (std::is_same_v<T, hir::NamedType> ||
                      std::is_same_v<T, hir::GenericType>)
          return type_node.path.empty() ? std::string{} : type_node.path.last().text;
        return {};
      },
      hir_.types.get(node.capability));

  // Prefer symbol identity. The name fallback keeps conformance checking
  // effective when a type expression has not retained its resolved symbol.
  std::function<hir::DeclId(hir::DeclId)> find_capability =
      [&](hir::DeclId id) -> hir::DeclId {
    if (!id.is_valid()) return hir::DeclId::invalid();
    return std::visit(
        [&](const auto &declaration) -> hir::DeclId {
          using T = std::decay_t<decltype(declaration)>;
          if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
            const bool symbol_matches =
                capability_symbol.is_valid() && declaration.symbol == capability_symbol;
            const bool name_matches =
                !capability_name.empty() && declaration.name.text == capability_name;
            return symbol_matches || name_matches ? id : hir::DeclId::invalid();
          } else if constexpr (std::is_same_v<T, hir::ModuleDeclaration>) {
            for (const auto child : declaration.declarations) {
              const auto found = find_capability(child);
              if (found.is_valid()) return found;
            }
          }
          return hir::DeclId::invalid();
        },
        hir_.declarations.get(id));
  };

  hir::DeclId capability_id = hir::DeclId::invalid();
  for (const auto root : hir_.root_modules) {
    capability_id = find_capability(root);
    if (capability_id.is_valid()) break;
  }
  if (!capability_id.is_valid()) return;

  const auto &capability =
      std::get<hir::CapabilityDeclaration>(hir_.declarations.get(capability_id));

  auto find_method = [&](const std::vector<hir::DeclId> &members,
                         const std::string &name) -> const hir::FunctionDeclaration * {
    for (const auto member : members) {
      if (!member.is_valid()) continue;
      const auto &declaration = hir_.declarations.get(member);
      if (const auto *function = std::get_if<hir::FunctionDeclaration>(&declaration);
          function && function->name.text == name)
        return function;
    }
    return nullptr;
  };

  for (const auto required_id : capability.members) {
    if (!required_id.is_valid()) continue;
    const auto *required = std::get_if<hir::FunctionDeclaration>(
        &hir_.declarations.get(required_id));
    if (!required) continue;

    const auto *actual = find_method(node.members, required->name.text);
    if (!actual) {
      diagnostics::report_invalid_type(
          context, node.info.slice,
          "implementation is missing capability method '" + required->name.text + "'");
      continue;
    }

    if (required->parameters.size() != actual->parameters.size()) {
      diagnostics::report_invalid_type(
          context, actual->info.slice,
          "method '" + required->name.text +
              "' has an incompatible number of parameters for its capability");
      continue;
    }

    const auto receiver_mode = [&](const hir::FunctionDeclaration &function) {
      if (function.parameters.empty()) return -1;
      const auto &pattern = hir_.patterns.get(function.parameters.front());
      const auto *self = std::get_if<hir::SelfPattern>(&pattern);
      if (!self) return 0;
      return self->by_reference ? 2 : 1;
    };

    if (receiver_mode(*required) != receiver_mode(*actual)) {
      diagnostics::report_invalid_type(
          context, actual->parameters.empty() ? actual->info.slice
                                              : std::visit([](const auto &p) { return p.info.slice; },
                                                           hir_.patterns.get(actual->parameters.front())),
          "method '" + required->name.text +
              "' has an incompatible receiver; capability and implementation must use the same self mode");
    }
  }
}

} // namespace celestia::semantic
