#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include <algorithm>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

TypeId TypeChecker::substitute_generic_type(TypeId type, const std::vector<TypeId> &parameters, const std::vector<TypeId> &arguments) {
  if (!type.is_valid()) return TypeId::invalid();
  for (size_t i = 0; i < parameters.size() && i < arguments.size(); ++i)
    if (type == parameters[i]) return arguments[i];

  const auto &base = context.get_env().types.get(type);
  if (base.kind != TypeKind::GenericInstance) return type;

  const auto &instance = static_cast<const GenericInstanceType &>(base);
  std::vector<TypeId> substituted;
  substituted.reserve(instance.arguments.size());
  bool changed = false;
  for (TypeId argument : instance.arguments) {
    TypeId replacement = substitute_generic_type(argument, parameters, arguments);
    if (!replacement.is_valid()) return TypeId::invalid();
    changed |= replacement != argument;
    substituted.push_back(replacement);
  }
  if (!changed) return type;
  return context.get_env().types.get_or_create_generic_instance(instance.constructor, substituted);
}

TypeId TypeChecker::check_generic_application(hir::GenericApplicationExpression &node) {
  const TypeId declaration_id = check_expression(node.expression);
  if (!declaration_id.is_valid()) return TypeId::invalid();

  const auto &declared = context.get_env().types.get(declaration_id);
  if (declared.kind != TypeKind::GenericDefinition) {
    diagnostics::report_invalid_type(context, node.info.slice, "generic arguments require a generic declaration");
    return TypeId::invalid();
  }

  const auto &generic = static_cast<const GenericDeclarationType &>(declared);
  if (generic.parameters.size() != node.arguments.size()) {
    diagnostics::report_invalid_type(
        context, node.info.slice,
        "wrong number of generic arguments: expected " + std::to_string(generic.parameters.size()) +
            ", found " + std::to_string(node.arguments.size()));
    return TypeId::invalid();
  }

  std::vector<TypeId> arguments;
  arguments.reserve(node.arguments.size());
  for (const auto argument : node.arguments) {
    const TypeId type = resolve_type(argument);
    if (!type.is_valid()) return TypeId::invalid();
    arguments.push_back(type);
  }

  if (!generic.definition.is_valid()) {
    // Built-in generic constructors such as array<T> have no nominal definition.
    return context.get_env().types.get_or_create_generic_instance(declaration_id, arguments);
  }

  const auto &definition = context.get_env().types.get(generic.definition);
  if (definition.kind == TypeKind::Struct || definition.kind == TypeKind::Enum) {
    return context.get_env().types.get_or_create_generic_instance(declaration_id, arguments);
  }
  if (definition.kind != TypeKind::Function) {
    diagnostics::report_invalid_type(context, node.info.slice, "generic application requires a function, struct, or enum declaration");
    return TypeId::invalid();
  }

  const auto &function = static_cast<const FunctionType &>(definition);
  std::vector<TypeId> parameters;
  parameters.reserve(function.params.size());
  for (const TypeId parameter : function.params) {
    const TypeId replacement = substitute_generic_type(parameter, generic.parameters, arguments);
    if (!replacement.is_valid()) return TypeId::invalid();
    parameters.push_back(replacement);
  }

  const TypeId return_type = substitute_generic_type(function.return_type, generic.parameters, arguments);
  if (!return_type.is_valid()) return TypeId::invalid();
  return context.get_env().types.create_function(std::move(parameters), return_type);
}

TypeId TypeChecker::get_member_type(TypeId type, std::string_view name) {
  if (!type.is_valid()) return TypeId::invalid();
  const auto &base = context.get_env().types.get(type);

  if (base.kind == TypeKind::Struct) {
    return static_cast<const StructType &>(base).get_member(std::string(name));
  }
  if (base.kind == TypeKind::Object) {
    return static_cast<const ObjectType &>(base).get_member(std::string(name));
  }
  if (base.kind != TypeKind::GenericInstance) return TypeId::invalid();

  const auto &instance = static_cast<const GenericInstanceType &>(base);
  const auto &constructor = context.get_env().types.get(instance.constructor);
  if (constructor.kind != TypeKind::GenericDefinition) return TypeId::invalid();

  const auto &generic = static_cast<const GenericDeclarationType &>(constructor);
  if (!generic.definition.is_valid() || context.get_env().types.get(generic.definition).kind != TypeKind::Struct) return TypeId::invalid();

  const auto &structure = static_cast<const StructType &>(context.get_env().types.get(generic.definition));
  const TypeId member_type = structure.get_member(std::string(name));
  if (!member_type.is_valid()) return TypeId::invalid();
  return substitute_generic_type(member_type, generic.parameters, instance.arguments);
}

const EnumVariant *TypeChecker::resolve_enum_variant(TypeId type, std::string_view name, SourceSlice slice, SymbolId &symbol) {
  if (!type.is_valid()) return nullptr;

  const auto &base = context.get_env().types.get(type);
  TypeId definition = type;
  if (base.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(base);
    const auto &constructor = context.get_env().types.get(instance.constructor);
    if (constructor.kind != TypeKind::GenericDefinition) return nullptr;
    definition = static_cast<const GenericDeclarationType &>(constructor).definition;
  }
  if (!definition.is_valid() || context.get_env().types.get(definition).kind != TypeKind::Enum) return nullptr;

  const auto &enum_type = static_cast<const EnumType &>(context.get_env().types.get(definition));
  const EnumVariant *variant = enum_type.get_variant(std::string(name));
  if (!variant) {
    diagnostics::report_invalid_type(context, slice, "enum '" + diagnostics::describe_type(context, type) + "' has no variant named '" + std::string(name) + "'");
    return nullptr;
  }

  symbol = variant->symbol;
  return variant;
}

TypeId TypeChecker::get_array_element_type(TypeId type) const {
  if (!type.is_valid()) return TypeId::invalid();
  const auto &base = context.get_env().types.get(type);
  if (base.kind != TypeKind::GenericInstance) return TypeId::invalid();
  const auto &instance = static_cast<const GenericInstanceType &>(base);
  if (instance.constructor != context.get_env().constructors.array_constructor || instance.arguments.size() != 1) return TypeId::invalid();
  return instance.arguments.front();
}

TypeId TypeChecker::check_member_access(hir::MemberAccessExpression &node) {
  const TypeId base_type = check_expression(node.base);
  if (!base_type.is_valid()) return TypeId::invalid();

  const auto &base = context.get_env().types.get(base_type);
  bool is_enum = base.kind == TypeKind::Enum;
  if (base.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(base);
    const auto &constructor = context.get_env().types.get(instance.constructor);
    if (constructor.kind == TypeKind::GenericDefinition) {
      const auto definition = static_cast<const GenericDeclarationType &>(constructor).definition;
      is_enum = definition.is_valid() && context.get_env().types.get(definition).kind == TypeKind::Enum;
    }
  }
  if (is_enum) {
    if (!resolve_enum_variant(base_type, node.member.text, node.member.info.slice, node.symbol)) return TypeId::invalid();
    return base_type;
  }

  const TypeId field_type = get_member_type(base_type, node.member.text);
  if (field_type.is_valid()) {
    // Preserve the declaration identity of struct fields in HIR. Generic
    // instances share the same nominal field symbol as their generic definition.
    TypeId structure_id = base_type;
    const auto &receiver_type = context.get_env().types.get(structure_id);
    if (receiver_type.kind == TypeKind::GenericInstance) {
      const auto &instance = static_cast<const GenericInstanceType &>(receiver_type);
      const auto &constructor = context.get_env().types.get(instance.constructor);
      if (constructor.kind == TypeKind::GenericDefinition)
        structure_id = static_cast<const GenericDeclarationType &>(constructor).definition;
    }
    if (structure_id.is_valid() && context.get_env().types.get(structure_id).kind == TypeKind::Struct) {
      const auto &structure = static_cast<const StructType &>(context.get_env().types.get(structure_id));
      const auto found = structure.member_lookup.find(node.member.text);
      if (found != structure.member_lookup.end())
        node.symbol = structure.members[found->second].symbol;
    }
    return field_type;
  }

  TypeId specialized_method_type = TypeId::invalid();
  std::function<const hir::FunctionDeclaration *(const std::vector<hir::DeclId> &)> find_method =
      [&](const std::vector<hir::DeclId> &declarations) -> const hir::FunctionDeclaration * {
    for (const auto declaration_id : declarations) {
      if (!declaration_id.is_valid()) continue;
      const auto &declaration = hir_.declarations.get(declaration_id);
      if (const auto *module = std::get_if<hir::ModuleDeclaration>(&declaration)) {
        if (const auto *found = find_method(module->declarations)) return found;
      } else if (const auto *implementation = std::get_if<hir::ImplementationDeclaration>(&declaration)) {
        TypeId target = resolve_type(implementation->target);
        std::vector<TypeId> generic_parameters;
        std::vector<TypeId> generic_arguments;
        if (target.is_valid() && !implementation->generic_parameters.empty()) {
          const auto &target_base = context.get_env().types.get(target);
          if (target_base.kind == TypeKind::GenericDefinition) {
            for (const auto &parameter : implementation->generic_parameters)
              generic_parameters.push_back(parameter.type);
            target = context.get_env().types.get_or_create_generic_instance(target, generic_parameters);
          }
        }
        if (!target.is_valid()) continue;

        // Match open generic implementation targets (Box<T>) with concrete
        // receiver types (Box<Int>) and retain the inferred substitution.
        if (!is_same_type(target, base_type)) {
          const auto &target_type = context.get_env().types.get(target);
          const auto &receiver_type = context.get_env().types.get(base_type);
          if (generic_parameters.empty() ||
              target_type.kind != TypeKind::GenericInstance ||
              receiver_type.kind != TypeKind::GenericInstance) continue;
          const auto &pattern = static_cast<const GenericInstanceType &>(target_type);
          const auto &concrete = static_cast<const GenericInstanceType &>(receiver_type);
          if (pattern.constructor != concrete.constructor ||
              pattern.arguments.size() != concrete.arguments.size()) continue;
          generic_arguments.assign(generic_parameters.size(), TypeId::invalid());
          auto infer = [&](auto &&self, TypeId expected, TypeId actual) -> bool {
            for (std::size_t i = 0; i < generic_parameters.size(); ++i) {
              if (expected != generic_parameters[i]) continue;
              if (!generic_arguments[i].is_valid()) { generic_arguments[i] = actual; return true; }
              return is_same_type(generic_arguments[i], actual);
            }
            const auto &expected_type = context.get_env().types.get(expected);
            if (expected_type.kind == TypeKind::GenericInstance) {
              const auto &expected_instance = static_cast<const GenericInstanceType &>(expected_type);
              const auto &actual_type = context.get_env().types.get(actual);
              if (actual_type.kind != TypeKind::GenericInstance) return false;
              const auto &actual_instance = static_cast<const GenericInstanceType &>(actual_type);
              if (expected_instance.constructor != actual_instance.constructor ||
                  expected_instance.arguments.size() != actual_instance.arguments.size()) return false;
              for (std::size_t i = 0; i < expected_instance.arguments.size(); ++i)
                if (!self(self, expected_instance.arguments[i], actual_instance.arguments[i])) return false;
              return true;
            }
            return is_same_type(expected, actual);
          };
          bool matches = true;
          for (std::size_t i = 0; i < pattern.arguments.size(); ++i)
            if (!infer(infer, pattern.arguments[i], concrete.arguments[i])) { matches = false; break; }
          if (!matches) continue;
          for (const auto argument : generic_arguments)
            if (!argument.is_valid()) { matches = false; break; }
          if (!matches) continue;
        } else if (!generic_parameters.empty()) {
          // A concrete type can still be matched when all generic parameters
          // are unused in the target only if no substitution is needed.
          generic_arguments = generic_parameters;
        }

        for (const auto member_id : implementation->members) {
          if (!member_id.is_valid()) continue;
          const auto *function = std::get_if<hir::FunctionDeclaration>(&hir_.declarations.get(member_id));
          if (!function || function->name.text != node.member.text) continue;
          if (generic_parameters.empty()) return function;

          TypeId function_definition = function->type;
          const auto &declared = context.get_env().types.get(function_definition);
          if (declared.kind == TypeKind::GenericDefinition)
            function_definition = static_cast<const GenericDeclarationType &>(declared).definition;
          if (!function_definition.is_valid() ||
              context.get_env().types.get(function_definition).kind != TypeKind::Function) return nullptr;
          const auto &signature = static_cast<const FunctionType &>(context.get_env().types.get(function_definition));
          std::vector<TypeId> parameters;
          for (const auto parameter : signature.params) {
            const TypeId specialized = substitute_generic_type(parameter, generic_parameters, generic_arguments);
            if (!specialized.is_valid()) return nullptr;
            parameters.push_back(specialized);
          }
          const TypeId result = substitute_generic_type(signature.return_type, generic_parameters, generic_arguments);
          if (!result.is_valid()) return nullptr;
          specialized_method_type = context.get_env().types.create_function(std::move(parameters), result);
          node.inferred_generic_arguments = generic_arguments;
          return function;
        }
      }
    }
    return nullptr;
  };

  for (const auto root : hir_.root_modules) {
    if (const auto *method = find_method({root})) {
      node.symbol = method->symbol;
      return specialized_method_type.is_valid() ? specialized_method_type : method->type;
    }
  }

  diagnostics::report_invalid_type(context, node.member.info.slice, "type '" + diagnostics::describe_type(context, base_type) + "' has no member named '" + node.member.text + "'");
  return TypeId::invalid();
}

void TypeChecker::bind_pattern(hir::PatternId id, TypeId type) {
  if (!id.is_valid() || !type.is_valid()) return;

  // set_type updates the HIR pattern node without re-running semantic checks.
  set_type(id, type);

  // Only NamedPattern owns a variable binding. EnumVariantPattern::symbol
  // identifies the variant itself, so it must not receive the scrutinee type.
  if (auto *named = std::get_if<hir::NamedPattern>(&hir_.patterns.get(id))) {
    if (named->symbol.is_valid()) context.get_env().symbols.get(named->symbol).type = type;
  }
}

TypeId TypeChecker::check_expression(hir::ExprId id, ExpectedType expected) {
  if (!id.is_valid()) return context.get_env().builtins.void_type;

  TypeId result = std::visit(
      [this, expected](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NumberLiteral>)
          return context.get_env().builtins.int_type;
        else if constexpr (std::is_same_v<T, hir::StringLiteral>)
          return context.get_env().builtins.string_type;
        else if constexpr (std::is_same_v<T, hir::BooleanLiteral>)
          return context.get_env().builtins.bool_type;
        else if constexpr (std::is_same_v<T, hir::NullLiteral>) {
          diagnostics::report_invalid_type(context, node.info.slice, "cannot infer the type of null without an expected type");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
          if (!node.symbol.is_valid()) { return TypeId::invalid(); }
          TypeId type = context.get_env().symbols.get(node.symbol).type;

          return type;
        } else if constexpr (std::is_same_v<T, hir::BinaryExpression>)
          return check_binary(node);
        else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
          TypeId operand = check_expression(node.operand);
          if (!operand.is_valid()) return operand;
          if (node.operation == UnaryOperation::Not) {
            if (!is_same_type(operand, context.get_env().builtins.bool_type)) {
              diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.operand)), context.get_env().builtins.bool_type, operand,
                                                node.info.slice);
              return TypeId::invalid();
            }
            return context.get_env().builtins.bool_type;
          }
          return operand;
        } else if constexpr (std::is_same_v<T, hir::GenericApplicationExpression>)
          return check_generic_application(node);
        else if constexpr (std::is_same_v<T, hir::CallExpression>)
          return check_call(node);
        else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
          TypeId target = check_expression(node.target);
          TypeId value = check_expression(node.value, ExpectedType{target, node.info.slice});
          if (!target.is_valid() || !value.is_valid() || !is_assignable(target, value)) {
            if (target.is_valid() && value.is_valid())
              diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.value)), target, value,
                                                std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.target)));
            return TypeId::invalid();
          }
          return target;
        } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>)
          return check_member_access(node);
        else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
          TypeId base = check_expression(node.base);
          TypeId index = check_expression(node.index, ExpectedType{context.get_env().builtins.int_type, node.info.slice});
          if (!base.is_valid() || !index.is_valid()) return TypeId::invalid();
          const TypeId element_type = get_array_element_type(base);
          if (element_type.is_valid()) return element_type;
          diagnostics::report_invalid_type(context, node.info.slice, "indexed expression is not an array");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::IfExpression>)
          return check_if(node, expected);
        else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
          TypeId condition = check_expression(node.condition, ExpectedType{context.get_env().builtins.bool_type, node.info.slice});
          if (!condition.is_valid()) return TypeId::invalid();

          ++loop_depth;
          TypeId body = check_expression(node.body);
          --loop_depth;

          if (!body.is_valid()) return TypeId::invalid();
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::BlockExpression>)
          return check_block(node, expected);
        else if constexpr (std::is_same_v<T, hir::ArrayLiteral>)
          return check_array(node, expected);
        else if constexpr (std::is_same_v<T, hir::StructLiteral>)
          return check_struct_literal(node, expected);
        else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
          for (const auto &field : node.fields) check_expression(field.value);
          diagnostics::report_invalid_type(context, node.info.slice, "object literal type inference is not implemented");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
          const TypeId value_type = check_expression(node.value);
          if (!value_type.is_valid()) return TypeId::invalid();
          if (node.arms.empty()) {
            diagnostics::report_invalid_type(context, node.info.slice,
                                             "match expression must contain at least one arm");
            return TypeId::invalid();
          }

          TypeId common = TypeId::invalid();
          bool has_irrefutable_arm = false;
          std::vector<SymbolId> covered_variants;

          for (auto &arm : node.arms) {
            if (!check_pattern(arm.pattern,
                               ExpectedType{value_type, arm.info.slice}).is_valid())
              return TypeId::invalid();

            const auto &pattern = hir_.patterns.get(arm.pattern);
            const bool is_irrefutable =
                std::holds_alternative<hir::NamedPattern>(pattern) ||
                std::holds_alternative<hir::WildcardPattern>(pattern);

            // Once an irrefutable pattern has appeared, later arms can never
            // be selected. Keep checking their types so diagnostics remain
            // complete, but report the unreachable arm.
            if (has_irrefutable_arm) {
              diagnostics::report_unreachable_code(context, arm.info.slice);
            } else if (is_irrefutable) {
              has_irrefutable_arm = true;
            } else if (const auto *variant_pattern =
                           std::get_if<hir::EnumVariantPattern>(&pattern)) {
              // A variant arm covers the entire variant only when every
              // payload position is itself irrefutable. Nested refutable
              // patterns are deliberately not counted as full coverage.
              const bool payload_is_irrefutable =
                  std::all_of(variant_pattern->arguments.begin(),
                              variant_pattern->arguments.end(),
                              [this](hir::PatternId argument) {
                                const auto &payload_pattern = hir_.patterns.get(argument);
                                return std::holds_alternative<hir::NamedPattern>(payload_pattern) ||
                                       std::holds_alternative<hir::WildcardPattern>(payload_pattern);
                              });

              if (payload_is_irrefutable) {
                if (std::find(covered_variants.begin(), covered_variants.end(),
                              variant_pattern->symbol) != covered_variants.end()) {
                  diagnostics::report_invalid_type(
                      context, arm.info.slice,
                      "duplicate match arm for enum variant '" +
                          variant_pattern->path.last().text + "'");
                  return TypeId::invalid();
                }
                covered_variants.push_back(variant_pattern->symbol);
              }
            }

            const TypeId arm_type = check_expression(arm.body, expected);
            if (!arm_type.is_valid()) return TypeId::invalid();
            common = common.is_valid()
                         ? (is_assignable(common, arm_type) ? common : arm_type)
                         : arm_type;
          }

          if (!has_irrefutable_arm) {
            TypeId definition = value_type;
            const auto &matched_type = context.get_env().types.get(value_type);
            if (matched_type.kind == TypeKind::GenericInstance) {
              const auto &instance =
                  static_cast<const GenericInstanceType &>(matched_type);
              const auto &constructor =
                  context.get_env().types.get(instance.constructor);
              if (constructor.kind == TypeKind::GenericDefinition)
                definition =
                    static_cast<const GenericDeclarationType &>(constructor).definition;
            }

            if (!definition.is_valid() ||
                context.get_env().types.get(definition).kind != TypeKind::Enum) {
              diagnostics::report_invalid_type(
                  context, node.info.slice,
                  "match expression is not exhaustive; add a wildcard arm");
              return TypeId::invalid();
            }

            const auto &enumeration =
                static_cast<const EnumType &>(context.get_env().types.get(definition));
            for (const auto &variant : enumeration.variants) {
              if (std::find(covered_variants.begin(), covered_variants.end(),
                            variant.symbol) == covered_variants.end()) {
                diagnostics::report_invalid_type(
                    context, node.info.slice,
                    "non-exhaustive match: missing enum variant '" +
                        variant.name + "'");
                return TypeId::invalid();
              }
            }
          }
          return common;
        }
        return TypeId::invalid();
      },
      hir_.expressions.get(id));

  if (result.is_valid()) {
    set_type(id, result);
    TypeId checked = check_expected(result, expected, std::visit([](const auto &node) { return node.info.slice; }, hir_.expressions.get(id)));
    return checked;
  }

  return result;
}

TypeId TypeChecker::check_binary(hir::BinaryExpression &node) {
  TypeId lhs = check_expression(node.lhs);
  TypeId rhs = check_expression(node.rhs);

  if (!lhs.is_valid() || !rhs.is_valid()) return TypeId::invalid();

  TypeId result = binary_result_type(node.operation, lhs, rhs);

  if (!result.is_valid()) {
    const SourceSlice lhs_slice = std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.lhs));
    const SourceSlice rhs_slice = std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.rhs));
    diagnostics::report_invalid_binary(context, node.info.slice, lhs_slice, rhs_slice, node.operation, lhs, rhs);
  } else {
  }

  return result;
}

TypeId TypeChecker::check_enum_constructor(hir::CallExpression &node, hir::MemberAccessExpression &member, TypeId enum_id) {
  const EnumVariant *variant = resolve_enum_variant(enum_id, member.member.text, member.member.info.slice, member.symbol);
  if (!variant) return TypeId::invalid();

  std::vector<TypeId> payload_types = variant->payload;
  const auto &enum_base = context.get_env().types.get(enum_id);
  if (enum_base.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(enum_base);
    const auto &generic_base = context.get_env().types.get(instance.constructor);
    if (generic_base.kind != TypeKind::GenericDefinition) return TypeId::invalid();
    const auto &generic = static_cast<const GenericDeclarationType &>(generic_base);
    for (auto &payload : payload_types) {
      payload = substitute_generic_type(payload, generic.parameters, instance.arguments);
      if (!payload.is_valid()) return TypeId::invalid();
    }
  }

  if (payload_types.size() != node.arguments.size()) {
    diagnostics::report_invalid_type(context, node.info.slice,
        "enum variant '" + variant->name + "' expects " + std::to_string(payload_types.size()) +
        " argument(s), found " + std::to_string(node.arguments.size()));
    return TypeId::invalid();
  }

  for (size_t i = 0; i < node.arguments.size(); ++i) {
    const TypeId expected = payload_types[i];
    const TypeId actual = check_expression(node.arguments[i], ExpectedType{expected, node.info.slice});
    if (!actual.is_valid()) return TypeId::invalid();

    if (!is_assignable(expected, actual)) {
      const SourceSlice actual_slice = std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.arguments[i]));
      diagnostics::report_type_mismatch(context, actual_slice, expected, actual, node.info.slice);
      return TypeId::invalid();
    }
  }

  return enum_id;
}

TypeId TypeChecker::check_call(hir::CallExpression &node) {
  auto &callee_expression = hir_.expressions.get(node.callee);

  // Enum constructors are a semantic case of CallExpression, not FunctionTypes.
  if (auto *member = std::get_if<hir::MemberAccessExpression>(&callee_expression)) {
    const TypeId base_type = check_expression(member->base);
    if (!base_type.is_valid()) return TypeId::invalid();
    const auto &base = context.get_env().types.get(base_type);
    bool is_enum = base.kind == TypeKind::Enum;
    if (base.kind == TypeKind::GenericInstance) {
      const auto &instance = static_cast<const GenericInstanceType &>(base);
      const auto &constructor = context.get_env().types.get(instance.constructor);
      if (constructor.kind == TypeKind::GenericDefinition) {
        const auto definition = static_cast<const GenericDeclarationType &>(constructor).definition;
        is_enum = definition.is_valid() && context.get_env().types.get(definition).kind == TypeKind::Enum;
      }
    }
    if (is_enum) return check_enum_constructor(node, *member, base_type);
  }

  std::vector<hir::ExprId> call_arguments;
  call_arguments.reserve(node.arguments.size() + 1);
  if (auto *member = std::get_if<hir::MemberAccessExpression>(&callee_expression))
    call_arguments.push_back(member->base);
  call_arguments.insert(call_arguments.end(), node.arguments.begin(), node.arguments.end());

  const TypeId callee = check_expression(node.callee);
  if (auto *member = std::get_if<hir::MemberAccessExpression>(&callee_expression)) {
    node.symbol = member->symbol;
    node.inferred_generic_arguments = member->inferred_generic_arguments;
  }
  if (!callee.is_valid()) return TypeId::invalid();

  auto &types = context.get_env().types;
  const auto &callee_type = types.get(callee);
  TypeId function_id = callee;
  std::vector<TypeId> generic_parameters;

  if (callee_type.kind == TypeKind::GenericDefinition) {
    const auto &generic = static_cast<const GenericDeclarationType &>(callee_type);
    if (!generic.definition.is_valid() || types.get(generic.definition).kind != TypeKind::Function) {
      diagnostics::report_invalid_type(context, node.info.slice, "called generic declaration is not a function");
      return TypeId::invalid();
    }
    function_id = generic.definition;
    generic_parameters = generic.parameters;
  } else if (callee_type.kind != TypeKind::Function) {
    diagnostics::report_invalid_type(context, node.info.slice, "called expression is not a function");
    return TypeId::invalid();
  }

  const auto &function = static_cast<const FunctionType &>(types.get(function_id));
  std::vector<SourceSlice> expected_type_slices(call_arguments.size(), node.info.slice);

  // Explicit type arguments are attached to the call so monomorphization can
  // specialize the original declaration even though the callee signature is concrete.
  if (auto *application = std::get_if<hir::GenericApplicationExpression>(&callee_expression)) {
    node.inferred_generic_arguments.clear();
    for (const auto argument : application->arguments) {
      const TypeId type = resolve_type(argument);
      if (!type.is_valid()) return TypeId::invalid();
      node.inferred_generic_arguments.push_back(type);
    }
    std::vector<SourceSlice> argument_slices;
    argument_slices.reserve(application->arguments.size());
    for (const auto argument : application->arguments) {
      argument_slices.push_back(std::visit([](const auto &type) { return type.info.slice; }, hir_.types.get(argument)));
    }
    for (size_t i = 0; i < expected_type_slices.size() && i < argument_slices.size(); ++i) {
      if (argument_slices[i].end.offset > argument_slices[i].begin.offset) expected_type_slices[i] = argument_slices[i];
    }
  }

  if (function.params.size() != call_arguments.size()) {
    diagnostics::report_invalid_type(context, node.info.slice, "wrong number of function arguments");
    return TypeId::invalid();
  }

  std::vector<TypeId> generic_arguments(generic_parameters.size(), TypeId::invalid());
  std::vector<TypeId> actual_argument_types;
  if (!generic_parameters.empty()) {
    actual_argument_types.reserve(call_arguments.size());

    auto infer = [&](auto &&self, TypeId pattern, TypeId actual) -> bool {
      for (size_t i = 0; i < generic_parameters.size(); ++i) {
        if (pattern != generic_parameters[i]) continue;
        if (!generic_arguments[i].is_valid()) {
          generic_arguments[i] = actual;
          return true;
        }
        return is_same_type(generic_arguments[i], actual);
      }

      const auto &pattern_type = types.get(pattern);
      if (pattern_type.kind == TypeKind::GenericInstance) {
        const auto &pattern_instance = static_cast<const GenericInstanceType &>(pattern_type);
        const auto &actual_type = types.get(actual);
        if (actual_type.kind != TypeKind::GenericInstance) return false;
        const auto &actual_instance = static_cast<const GenericInstanceType &>(actual_type);
        if (pattern_instance.constructor != actual_instance.constructor ||
            pattern_instance.arguments.size() != actual_instance.arguments.size()) return false;
        for (size_t i = 0; i < pattern_instance.arguments.size(); ++i) {
          if (!self(self, pattern_instance.arguments[i], actual_instance.arguments[i])) return false;
        }
        return true;
      }
      return is_assignable(pattern, actual);
    };

    for (size_t i = 0; i < call_arguments.size(); ++i) {
      const TypeId actual = check_expression(call_arguments[i]);
      if (!actual.is_valid()) return TypeId::invalid();
      actual_argument_types.push_back(actual);
      if (!infer(infer, function.params[i], actual)) {
        diagnostics::report_type_mismatch(
            context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(call_arguments[i])),
            function.params[i], actual, expected_type_slices[i]);
        return TypeId::invalid();
      }
    }

    for (size_t i = 0; i < generic_arguments.size(); ++i) {
      if (!generic_arguments[i].is_valid()) {
        diagnostics::report_invalid_type(context, node.info.slice, "could not infer generic argument " + std::to_string(i + 1));
        return TypeId::invalid();
      }
    }
    node.inferred_generic_arguments = generic_arguments;
  } else if (!std::holds_alternative<hir::GenericApplicationExpression>(callee_expression) &&
             !std::holds_alternative<hir::MemberAccessExpression>(callee_expression)) {
    node.inferred_generic_arguments.clear();
  }

  std::vector<TypeId> parameter_types;
  parameter_types.reserve(function.params.size());
  for (const TypeId parameter : function.params) {
    const TypeId specialized = generic_parameters.empty()
        ? parameter
        : substitute_generic_type(parameter, generic_parameters, generic_arguments);
    if (!specialized.is_valid()) return TypeId::invalid();
    parameter_types.push_back(specialized);
  }

  const TypeId return_type = generic_parameters.empty()
      ? function.return_type
      : substitute_generic_type(function.return_type, generic_parameters, generic_arguments);
  if (!return_type.is_valid()) {
    if (function.return_state == ReturnTypeState::Pending) {
      diagnostics::report_invalid_type(context, node.info.slice, "recursive function requires an explicit return type (for example, '-> Int')");
    }
    return TypeId::invalid();
  }

  for (size_t i = 0; i < call_arguments.size(); ++i) {
    if (!generic_parameters.empty()) {
      if (!is_assignable(parameter_types[i], actual_argument_types[i])) {
        diagnostics::report_type_mismatch(
            context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(call_arguments[i])),
            parameter_types[i], actual_argument_types[i], expected_type_slices[i]);
        return TypeId::invalid();
      }
      continue;
    }

    const TypeId actual = check_expression(call_arguments[i], ExpectedType{parameter_types[i], expected_type_slices[i]});
    if (!actual.is_valid() || !is_assignable(parameter_types[i], actual)) return TypeId::invalid();
  }

  return return_type;
}

TypeId TypeChecker::check_if(hir::IfExpression &node, ExpectedType expected) {
  TypeId condition = check_expression(node.condition, ExpectedType{context.get_env().builtins.bool_type, node.info.slice});
  if (!condition.is_valid()) return TypeId::invalid();

  TypeId then_type = check_expression(node.then_branch, expected);
  if (!then_type.is_valid()) return TypeId::invalid();

  const FlowResult then_flow = flow_analyzer.analyze(node.then_branch);

  if (!node.else_branch.is_valid()) {
    // An if without else always has a path that continues after the expression.
    if (then_flow.falls_through && !is_same_type(then_type, context.get_env().builtins.void_type)) {
      diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.then_branch)), context.get_env().builtins.void_type, then_type,
                                        node.info.slice);
      return TypeId::invalid();
    }
    return context.get_env().builtins.void_type;
  }

  TypeId else_type = check_expression(node.else_branch, expected);
  if (!else_type.is_valid()) return TypeId::invalid();

  const FlowResult else_flow = flow_analyzer.analyze(node.else_branch);

  // A branch that cannot reach the merge point does not contribute a value type.
  if (!then_flow.falls_through && !else_flow.falls_through) return context.get_env().builtins.never_type;
  if (!then_flow.falls_through) return else_type;
  if (!else_flow.falls_through) return then_type;

  if (expected.is_valid()) return expected.type;
  if (is_assignable(then_type, else_type)) return then_type;
  if (is_assignable(else_type, then_type)) return else_type;

  diagnostics::report_type_mismatch(context, node.info.slice, then_type, else_type, node.info.slice);
  return TypeId::invalid();
}

TypeId TypeChecker::check_block(hir::BlockExpression &node, ExpectedType expected) {
  for (const auto &item : node.items) {
    const TypeId item_type = std::visit(
        [this](auto id) -> TypeId {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            return check_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            return check_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            return check_expression(id);
          return TypeId::invalid();
        },
        item.value);

    // Do not swallow semantic errors from declarations, statements, or
    // expressions inside a block.
    if (!item_type.is_valid()) return TypeId::invalid();
  }
  TypeId result = node.value.is_valid() ? check_expression(node.value, expected) : context.get_env().builtins.void_type;
  node.type = result;
  return result;
}

TypeId TypeChecker::check_array(hir::ArrayLiteral &node, ExpectedType expected) {
  TypeId element_type = get_array_element_type(expected.type);
  for (auto element : node.elements) {
    TypeId actual = check_expression(element, element_type.is_valid() ? ExpectedType{element_type, node.info.slice} : ExpectedType::none());
    if (!actual.is_valid()) return TypeId::invalid();
    if (!element_type.is_valid())
      element_type = actual;
    else if (!is_assignable(element_type, actual)) {
      diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(element)), element_type, actual, node.info.slice);
      return TypeId::invalid();
    }
  }
  if (!element_type.is_valid()) {
    diagnostics::report_cannot_infer(context, node.info.slice);
    return TypeId::invalid();
  }
  if (expected.is_valid()) return expected.type;
  return context.get_env().types.get_or_create_generic_instance(context.get_env().constructors.array_constructor, {element_type});
}

TypeId TypeChecker::check_struct_literal(hir::StructLiteral &node, ExpectedType expected) {
  const TypeId structure_type = expected.is_valid() ? expected.type : resolve_type(node.type_expression);
  if (!structure_type.is_valid()) return TypeId::invalid();

  const auto &base = context.get_env().types.get(structure_type);
  if (base.kind != TypeKind::Struct && base.kind != TypeKind::GenericInstance) {
    diagnostics::report_invalid_type(context, node.info.slice, "struct literal requires a struct type");
    return TypeId::invalid();
  }

  for (const auto &field : node.fields) {
    const TypeId field_type = get_member_type(structure_type, field.name.text);
    if (!field_type.is_valid()) {
      diagnostics::report_invalid_type(context, field.info.slice, "struct has no field '" + field.name.text + "'");
      return TypeId::invalid();
    }
    const TypeId actual = check_expression(field.value, ExpectedType{field_type, field.info.slice});
    if (!actual.is_valid() || !is_assignable(field_type, actual)) return TypeId::invalid();
  }
  return structure_type;
}

TypeId TypeChecker::check_statement(hir::StmtId id) {
  if (!id.is_valid()) return TypeId::invalid();
  return std::visit(
      [this](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
          return check_expression(node.expression);
        else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
          return check_return(node);
        else if constexpr (std::is_same_v<T, hir::BreakStatement> || std::is_same_v<T, hir::ContinueStatement>) {
          if (loop_depth == 0) {
            const char *name = std::is_same_v<T, hir::BreakStatement> ? "break" : "continue";
            diagnostics::report_invalid_type(context, node.info.slice, std::string("'") + name + "' outside loop");
            return TypeId::invalid();
          }
          return context.get_env().builtins.never_type;
        }
        return TypeId::invalid();
      },
      hir_.statements.get(id));
}

TypeId TypeChecker::check_return(hir::ReturnStatement &node) {
  TypeId function_id = current_function();
  if (!function_id.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "return outside function");
    return TypeId::invalid();
  }
  auto &function = static_cast<FunctionType &>(context.get_env().types.get(function_id));
  TypeId actual = node.value.is_valid() ? check_expression(node.value) : context.get_env().builtins.void_type;
  if (!actual.is_valid()) return TypeId::invalid();

  // ReturnStatement slices may be empty in the current parser. The returned
  // expression always carries its own source location, so use it for diagnostics.
  const SourceSlice actual_slice = node.value.is_valid() ? std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.value)) : node.info.slice;

  if (function.return_state == ReturnTypeState::Pending) {
    function.return_type = actual;
    function.return_state = ReturnTypeState::Inferred;
  } else if (!is_assignable(function.return_type, actual)) {
    diagnostics::report_type_mismatch(context, actual_slice, function.return_type, actual, node.info.slice);
    return TypeId::invalid();
  }
  return context.get_env().builtins.never_type;
}

} // namespace celestia::semantic
