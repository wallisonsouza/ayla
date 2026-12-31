#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/types/type.hpp"

#include <functional>
#include <type_traits>

namespace celestia::semantic {

TypeId TypeChecker::check_implementation(hir::ImplementationDeclaration &node) {
  TypeId target_type = resolve_type(node.target);
  // In "Box: impl<T>", the target names the generic definition while the
  // implementation receiver is Box<T>. Build that open generic instance.
  if (target_type.is_valid() && !node.generic_parameters.empty()) {
    const auto &base = context.get_env().types.get(target_type);
    if (base.kind == TypeKind::GenericDefinition) {
      std::vector<TypeId> arguments;
      arguments.reserve(node.generic_parameters.size());
      for (const auto &parameter : node.generic_parameters) arguments.push_back(parameter.type);
      target_type = context.get_env().types.get_or_create_generic_instance(target_type, arguments);
    }
  }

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
  // Generic parameters belong to the implementation scope and must be
  // registered before resolving its target, capability, and member signatures.
  if (!register_generic_parameters(node.generic_parameters, node.info.slice)) return;

  TypeId target_type = resolve_type(node.target);
  // Resolve the target as Box<T>, not the unspecialized Box constructor.
  if (target_type.is_valid() && !node.generic_parameters.empty()) {
    const auto &base = context.get_env().types.get(target_type);
    if (base.kind == TypeKind::GenericDefinition) {
      std::vector<TypeId> arguments;
      arguments.reserve(node.generic_parameters.size());
      for (const auto &parameter : node.generic_parameters) arguments.push_back(parameter.type);
      target_type = context.get_env().types.get_or_create_generic_instance(target_type, arguments);
    }
  }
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
          context, required->name.info.slice,
          "implementation is missing capability method '" + required->name.text + "'");
      continue;
    }

    if (required->parameters.size() != actual->parameters.size()) {
      diagnostics::report_invalid_type(
          context, actual->name.info.slice,
          "method '" + required->name.text +
              "' has an incompatible number of parameters for its capability");
      continue;
    }

    const auto receiver_mode = [&](const hir::FunctionDeclaration &function) {
      if (function.parameters.empty()) return -1;
      const auto &pattern = hir_.patterns.get(function.parameters.front());
      const auto *self = std::get_if<hir::SelfPattern>(&pattern);
      if (!self) return 0;
      if (self->mutable_receiver) return 3;
      return self->by_reference ? 2 : 1;
    };

    const auto receiver_slice = [](const hir::FunctionDeclaration &function,
                                    const hir::HIR &hir) {
      if (function.parameters.empty()) return function.info.slice;
      return std::visit([](const auto &pattern) { return pattern.info.slice; },
                        hir.patterns.get(function.parameters.front()));
    };

    if (receiver_mode(*required) != receiver_mode(*actual)) {
      diagnostics::report_invalid_type(
          context, receiver_slice(*actual, hir_),
          "method '" + required->name.text +
              "' has an incompatible receiver; capability and implementation must use the same self mode");
      continue;
    }

    // Compare the resolved semantic signatures, not the source spelling of
    // parameter names or type expressions. The receiver is intentionally
    // excluded: capability Self and the implementation target are different
    // TypeIds, but represent the same receiver contract.
    const auto get_function_type = [&](const hir::FunctionDeclaration &function)
        -> const FunctionType * {
      if (!function.type.is_valid()) return nullptr;
      TypeId type_id = function.type;
      const auto &declared_type = context.get_env().types.get(type_id);
      if (declared_type.kind == TypeKind::GenericDefinition)
        type_id = static_cast<const GenericDeclarationType &>(declared_type).definition;
      if (!type_id.is_valid()) return nullptr;
      const auto &resolved_type = context.get_env().types.get(type_id);
      if (resolved_type.kind != TypeKind::Function) return nullptr;
      return &static_cast<const FunctionType &>(resolved_type);
    };

    const auto *required_type = get_function_type(*required);
    const auto *actual_type = get_function_type(*actual);
    if (!required_type || !actual_type) {
      diagnostics::report_invalid_type(
          context, actual->name.info.slice,
          "cannot verify the resolved signature of capability method '" +
              required->name.text + "'");
      continue;
    }

    if (required_type->params.size() != actual_type->params.size()) {
      diagnostics::report_invalid_type(
          context, actual->name.info.slice,
          "method '" + required->name.text +
              "' has an incompatible number of resolved parameter types");
      continue;
    }

    // A generic capability declaration has its own parameter identities.
    // Substitute Container<Tcap> with the arguments used by this impl before
    // comparing its method signatures against the implementation's Timpl.
    std::vector<TypeId> capability_parameters;
    std::vector<TypeId> capability_arguments;
    const TypeId capability_type_id = resolve_type(node.capability);
    if (capability_type_id.is_valid()) {
      const auto &capability_instance_type = context.get_env().types.get(capability_type_id);
      if (capability_instance_type.kind == TypeKind::GenericInstance) {
        const auto &instance = static_cast<const GenericInstanceType &>(capability_instance_type);
        const auto &constructor_type = context.get_env().types.get(instance.constructor);
        if (constructor_type.kind == TypeKind::GenericDefinition) {
          capability_parameters = static_cast<const GenericDeclarationType &>(constructor_type).parameters;
          capability_arguments = instance.arguments;
        }
      }
    }
    auto specialize_required = [&](TypeId type) {
      return capability_parameters.empty()
          ? type
          : substitute_generic_type(type, capability_parameters, capability_arguments);
    };

    for (std::size_t i = 1; i < required_type->params.size(); ++i) {
      const TypeId required_parameter = specialize_required(required_type->params[i]);
      if (!required_parameter.is_valid() || !is_same_type(required_parameter, actual_type->params[i])) {
        const SourceSlice parameter_slice =
            i < actual->parameters.size()
                ? std::visit([](const auto &pattern) { return pattern.info.slice; },
                             hir_.patterns.get(actual->parameters[i]))
                : actual->info.slice;
        diagnostics::report_invalid_type(
            context, parameter_slice,
            "parameter " + std::to_string(i) + " of method '" +
                required->name.text +
                "' has a type incompatible with its capability declaration");
      }
    }

    const TypeId required_return =
        specialize_required(required_type->return_type.is_valid()
            ? required_type->return_type
            : context.get_env().builtins.void_type);
    const TypeId actual_return =
        actual_type->return_type.is_valid()
            ? actual_type->return_type
            : context.get_env().builtins.void_type;

    if (!is_same_type(required_return, actual_return)) {
      diagnostics::report_invalid_type(
          context,
          actual->return_type.is_valid()
              ? std::visit([](const auto &type_node) { return type_node.info.slice; },
                           hir_.types.get(actual->return_type))
              : actual->name.info.slice,
          "method '" + required->name.text +
              "' has a return type incompatible with its capability declaration");
    }
  }
}

} // namespace celestia::semantic
