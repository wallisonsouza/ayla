#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/types/type.hpp"

#include <string>
#include <type_traits>
#include <vector>

namespace celestia::semantic {

TypeId TypeChecker::check_named_pattern(hir::NamedPattern &node, ExpectedType expected) {
  TypeId type = expected.type;

  if (node.annotation.is_valid()) {
    const TypeId annotated = resolve_type(node.annotation);
    if (!annotated.is_valid()) return TypeId::invalid();

    if (type.is_valid() && !is_assignable(type, annotated)) {
      const SourceSlice annotation_slice =
          std::visit([](const auto &type_node) { return type_node.info.slice; },
                     hir_.types.get(node.annotation));
      diagnostics::report_type_mismatch(
          context, annotation_slice, type, annotated, expected.slice);
      return TypeId::invalid();
    }
    type = annotated;
  }

  if (!type.is_valid() && node.symbol.is_valid())
    type = context.get_env().symbols.get(node.symbol).type;

  if (type.is_valid()) {
    node.type = type;
    if (node.symbol.is_valid())
      context.get_env().symbols.get(node.symbol).type = type;
  }

  return type;
}

TypeId TypeChecker::check_self_pattern(hir::SelfPattern &node, ExpectedType expected) {
  if (!expected.type.is_valid()) {
    diagnostics::report_invalid_type(
        context, node.info.slice,
        "cannot determine the type of 'self' outside a capability or implementation receiver");
    return TypeId::invalid();
  }

  node.type = expected.type;

  // SelfPattern owns the receiver binding collected by the symbol collector.
  // Propagate the implementation target type to that symbol so expressions
  // such as self.field can be checked against the target struct.
  if (node.symbol.is_valid())
    context.get_env().symbols.get(node.symbol).type = expected.type;

  return expected.type;
}

TypeId TypeChecker::check_enum_variant_pattern(
    hir::EnumVariantPattern &node, ExpectedType expected) {
  if (!expected.type.is_valid() || node.path.empty()) {
    diagnostics::report_invalid_type(
        context, node.info.slice,
        "enum variant pattern requires an expected enum type");
    return TypeId::invalid();
  }

  TypeId enum_definition = expected.type;
  const auto &scrutinee_type = context.get_env().types.get(expected.type);
  if (scrutinee_type.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(scrutinee_type);
    const auto &constructor = context.get_env().types.get(instance.constructor);
    if (constructor.kind == TypeKind::GenericDefinition)
      enum_definition =
          static_cast<const GenericDeclarationType &>(constructor).definition;
  }

  if (!enum_definition.is_valid() ||
      context.get_env().types.get(enum_definition).kind != TypeKind::Enum) {
    diagnostics::report_invalid_type(
        context, node.info.slice,
        "enum variant pattern cannot match value of type '" +
            diagnostics::describe_type(context, expected.type) + "'");
    return TypeId::invalid();
  }

  const auto *variant = resolve_enum_variant(
      expected.type, node.path.last().text, node.info.slice, node.symbol);
  if (!variant) return TypeId::invalid();

  node.type = expected.type;
  std::vector<TypeId> payload_types = variant->payload;

  const auto &matched_type = context.get_env().types.get(expected.type);
  if (matched_type.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(matched_type);
    const auto &constructor = context.get_env().types.get(instance.constructor);
    if (constructor.kind != TypeKind::GenericDefinition)
      return TypeId::invalid();

    const auto &generic = static_cast<const GenericDeclarationType &>(constructor);
    for (auto &payload_type : payload_types) {
      payload_type = substitute_generic_type(
          payload_type, generic.parameters, instance.arguments);
      if (!payload_type.is_valid()) return TypeId::invalid();
    }
  }

  if (payload_types.size() != node.arguments.size()) {
    diagnostics::report_invalid_type(
        context, node.info.slice,
        "enum variant pattern '" + variant->name + "' expects " +
            std::to_string(payload_types.size()) + " payload pattern(s), found " +
            std::to_string(node.arguments.size()));
    return TypeId::invalid();
  }

  for (size_t i = 0; i < node.arguments.size(); ++i) {
    const TypeId argument_type = check_pattern(
        node.arguments[i], ExpectedType{payload_types[i], node.info.slice});
    if (!argument_type.is_valid() ||
        !is_assignable(payload_types[i], argument_type))
      return TypeId::invalid();
  }

  return expected.type;
}

TypeId TypeChecker::check_wildcard_pattern(
    hir::WildcardPattern &, ExpectedType expected) {
  return expected.type;
}

TypeId TypeChecker::check_pattern(hir::PatternId id, ExpectedType expected) {
  if (!id.is_valid()) return TypeId::invalid();

  return std::visit(
      [this, expected](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedPattern>)
          return check_named_pattern(node, expected);
        else if constexpr (std::is_same_v<T, hir::SelfPattern>)
          return check_self_pattern(node, expected);
        else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>)
          return check_enum_variant_pattern(node, expected);
        else if constexpr (std::is_same_v<T, hir::WildcardPattern>)
          return check_wildcard_pattern(node, expected);
      },
      hir_.patterns.get(id));
}

} // namespace celestia::semantic
