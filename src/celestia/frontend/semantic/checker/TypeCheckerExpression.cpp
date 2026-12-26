#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include "debug/Trace.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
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
  const TypeId base_type = check_expression(node.expression);
  if (!base_type.is_valid()) return TypeId::invalid();

  const auto &base = context.get_env().types.get(base_type);
  if (base.kind != TypeKind::Function) {
    diagnostics::report_invalid_type(context, node.info.slice, "generic arguments can only be applied to a generic function");
    return TypeId::invalid();
  }

  const auto &function = static_cast<const FunctionType &>(base);
  if (function.generic_parameters.size() != node.arguments.size()) {
    diagnostics::report_invalid_type(context, node.info.slice, "wrong number of generic arguments: expected " + std::to_string(function.generic_parameters.size()) + ", found " + std::to_string(node.arguments.size()));
    return TypeId::invalid();
  }
  if (function.generic_parameters.empty()) {
    diagnostics::report_invalid_type(context, node.info.slice, "function is not generic");
    return TypeId::invalid();
  }

  std::vector<TypeId> arguments;
  arguments.reserve(node.arguments.size());
  for (hir::TypeExprId argument : node.arguments) {
    TypeId argument_type = resolve_type(argument);
    if (!argument_type.is_valid()) return TypeId::invalid();
    arguments.push_back(argument_type);
  }

  std::vector<TypeId> parameters;
  parameters.reserve(function.params.size());
  for (TypeId parameter : function.params) {
    TypeId replacement = substitute_generic_type(parameter, function.generic_parameters, arguments);
    if (!replacement.is_valid()) return TypeId::invalid();
    parameters.push_back(replacement);
  }

  TypeId return_type = substitute_generic_type(function.return_type, function.generic_parameters, arguments);
  if (!return_type.is_valid()) return TypeId::invalid();
  return context.get_env().types.create_function(std::move(parameters), return_type);
}

TypeId TypeChecker::check_member_access(hir::MemberAccessExpression &node) {
  TypeId base_type = check_expression(node.base);

  if (!base_type.is_valid()) return TypeId::invalid();

  const auto &base = context.get_env().types.get(base_type);

  switch (base.kind) {
  case TypeKind::Struct: {
    const auto &structure = static_cast<const StructType &>(base);

    TypeId member = structure.get_member(node.member.text);

    if (!member.is_valid()) {
      diagnostics::report_invalid_type(context, node.member.info.slice, "struct '" + diagnostics::describe_type(context, base_type) + "' has no field named '" + node.member.text + "'");

      return TypeId::invalid();
    }

    return member;
  }

  case TypeKind::Enum: {
    const auto &enum_type = static_cast<const EnumType &>(base);

    const EnumVariant *variant = enum_type.get_variant(node.member.text);

    if (!variant) {
      diagnostics::report_invalid_type(context, node.member.info.slice, "enum '" + diagnostics::describe_type(context, base_type) + "' has no variant named '" + node.member.text + "'");

      return TypeId::invalid();
    }

    // A variante pertence ao próprio tipo do enum.
    return base_type;
  }

  case TypeKind::Object: {
    const auto &object = static_cast<const ObjectType &>(base);

    TypeId member = object.get_member(node.member.text);

    if (!member.is_valid()) {
      diagnostics::report_invalid_type(context, node.member.info.slice, "object has no member named '" + node.member.text + "'");

      return TypeId::invalid();
    }

    return member;
  }

  default: diagnostics::report_invalid_type(context, node.member.info.slice, "type '" + diagnostics::describe_type(context, base_type) + "' does not support member access"); return TypeId::invalid();
  }
}
TypeId TypeChecker::check_pattern(hir::PatternId id, ExpectedType expected) {
  if (!id.is_valid()) return TypeId::invalid();
  TypeId result = std::visit(
      [this, expected](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          TypeId type = expected.type;
          if (node.annotation.is_valid()) {
            TypeId annotated = resolve_type(node.annotation);
            if (!annotated.is_valid()) return TypeId::invalid();
            if (type.is_valid() && !is_assignable(type, annotated)) {
              diagnostics::report_type_mismatch(context,node.info.slice, type, annotated, node.info.slice);
              return TypeId::invalid();
            }
            type = annotated;
          }
          if (!type.is_valid() && node.symbol.is_valid()) type = context.get_env().symbols.get(node.symbol).type;
          if (type.is_valid()) {
            node.type = type;
            if (node.symbol.is_valid()) context.get_env().symbols.get(node.symbol).type = type;
            debug::Trace::log(debug::Category::TypeChecker, "Binding '{}' -> {}", node.name.text, diagnostics::describe_type(context, type));
          } else {
            debug::Trace::log(debug::Category::TypeChecker, "Binding '{}' has no inferred type yet", node.name.text);
          }
          return type;
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          if (!node.symbol.is_valid()) return TypeId::invalid();
          TypeId type = context.get_env().symbols.get(node.symbol).type;
          node.type = type;
          for (auto argument : node.arguments) check_pattern(argument, ExpectedType::none());
          return type;
        } else {
          return expected.type;
        }
      },
      hir_.patterns.get(id));
  if (result.is_valid()) debug::Trace::log(debug::Category::TypeChecker, "Pattern type -> {}", diagnostics::describe_type(context, result));
  return result;
}

void TypeChecker::bind_pattern(hir::PatternId id, TypeId type) {
  if (!id.is_valid() || !type.is_valid()) return;

  // set_type updates the HIR pattern node without re-running semantic checks.
  set_type(id, type);

  // Only NamedPattern owns a variable binding. EnumVariantPattern::symbol
  // identifies the variant itself, so it must not receive the scrutinee type.
  if (auto *named = std::get_if<hir::NamedPattern>(&hir_.patterns.get(id))) {
    if (named->symbol.is_valid()) context.get_env().symbols.get(named->symbol).type = type;

    debug::Trace::log(debug::Category::TypeChecker, "Binding '{}' -> {}", named->name.text, diagnostics::describe_type(context, type));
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
          if (!node.symbol.is_valid()) {
            debug::Trace::log(debug::Category::TypeChecker, "Identifier '{}' has no resolved symbol", node.name.text);
            return TypeId::invalid();
          }
          TypeId type = context.get_env().symbols.get(node.symbol).type;
          debug::Trace::log(debug::Category::TypeChecker, "Identifier '{}' -> symbol {} : {}", node.name.text, node.symbol.index(), diagnostics::describe_type(context, type));
          return type;
        } else if constexpr (std::is_same_v<T, hir::BinaryExpression>)
          return check_binary(node);
        else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
          TypeId operand = check_expression(node.operand);
          if (!operand.is_valid()) return operand;
          if (node.operation == UnaryOperation::Not) {
            if (!is_same_type(operand, context.get_env().builtins.bool_type)) {
              diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.operand)), context.get_env().builtins.bool_type, operand, node.info.slice);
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
            if (target.is_valid() && value.is_valid()) diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.value)), target, value, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.target)));
            return TypeId::invalid();
          }
          return target;
        } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>)
          return check_member_access(node);
        else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
          TypeId base = check_expression(node.base);
          TypeId index = check_expression(node.index, ExpectedType{context.get_env().builtins.int_type, node.info.slice});
          if (!base.is_valid() || !index.is_valid()) return TypeId::invalid();
          const auto &type = context.get_env().types.get(base);
          if (type.kind == TypeKind::GenericInstance) {
            const auto &instance = static_cast<const GenericInstanceType &>(type);
            if (instance.constructor == context.get_env().constructors.array_constructor && instance.arguments.size() == 1) return instance.arguments.front();
          }
          diagnostics::report_invalid_type(context, node.info.slice, "indexed expression is not an array");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::IfExpression>)
          return check_if(node, expected);
        else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
          check_expression(node.condition, ExpectedType{context.get_env().builtins.bool_type, node.info.slice});
          check_expression(node.body);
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
          TypeId value = check_expression(node.value);
          TypeId common = TypeId::invalid();
          for (auto &arm : node.arms) {
            check_pattern(arm.pattern, ExpectedType::none());
            TypeId arm_type = check_expression(arm.body, expected);
            if (!arm_type.is_valid()) return TypeId::invalid();
            common = common.is_valid() ? (is_assignable(common, arm_type) ? common : arm_type) : arm_type;
          }
          (void)value;
          return common;
        }
        return TypeId::invalid();
      },
      hir_.expressions.get(id));

  if (result.is_valid()) {
    set_type(id, result);
    TypeId checked = check_expected(result, expected, std::visit([](const auto &node) { return node.info.slice; }, hir_.expressions.get(id)));
    if (checked.is_valid()) debug::Trace::log(debug::Category::TypeChecker, "Expression inferred as {}", diagnostics::describe_type(context, checked));
    return checked;
  }
  debug::Trace::log(debug::Category::TypeChecker, "Expression type could not be determined");
  return result;
}

TypeId TypeChecker::check_binary(hir::BinaryExpression &node) {
  TypeId lhs = check_expression(node.lhs);
  TypeId rhs = check_expression(node.rhs);

  if (!lhs.is_valid() || !rhs.is_valid()) return TypeId::invalid();

  debug::Trace::log(debug::Category::TypeChecker, "Binary '{}' : {} and {}", binary_operation_string(node.operation), diagnostics::describe_type(context, lhs), diagnostics::describe_type(context, rhs));

  TypeId result = binary_result_type(node.operation, lhs, rhs);

  if (!result.is_valid()) {
    const SourceSlice lhs_slice = std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.lhs));
    const SourceSlice rhs_slice = std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.rhs));
    diagnostics::report_invalid_binary(context, node.info.slice, lhs_slice, rhs_slice, node.operation, lhs, rhs);
  } else {
    debug::Trace::log(debug::Category::TypeChecker, "Binary result -> {}", diagnostics::describe_type(context, result));
  }

  return result;
}

TypeId TypeChecker::check_enum_constructor(hir::CallExpression &node, hir::MemberAccessExpression &member, TypeId enum_id) {
  const auto &base = context.get_env().types.get(enum_id);
  if (base.kind != TypeKind::Enum) return TypeId::invalid();

  const auto &enum_type = static_cast<const EnumType &>(base);
  const EnumVariant *variant = enum_type.get_variant(member.member.text);

  if (!variant) {
    diagnostics::report_invalid_type(context, member.member.info.slice, "enum '" + diagnostics::describe_type(context, enum_id) + "' has no variant named '" + member.member.text + "'");
    return TypeId::invalid();
  }

  if (variant->payload.size() != node.arguments.size()) {
    diagnostics::report_invalid_type(context, node.info.slice, "enum variant '" + variant->name + "' expects " + std::to_string(variant->payload.size()) + " argument(s), found " + std::to_string(node.arguments.size()));
    return TypeId::invalid();
  }

  for (size_t i = 0; i < node.arguments.size(); ++i) {
    const TypeId expected = variant->payload[i];

    debug::Trace::log(debug::Category::TypeChecker, "Enum variant '{}.{}' argument {} expects {}", diagnostics::describe_type(context, enum_id), variant->name, i, diagnostics::describe_type(context, expected));

    const TypeId actual = check_expression(node.arguments[i], ExpectedType{expected, node.info.slice});
    if (!actual.is_valid()) return TypeId::invalid();

    if (!is_assignable(expected, actual)) {
      const SourceSlice actual_slice = std::visit([](const auto &expression) { return expression.info.slice; }, hir_.expressions.get(node.arguments[i]));
      diagnostics::report_type_mismatch(context, actual_slice, expected, actual, node.info.slice);
      return TypeId::invalid();
    }
  }

  debug::Trace::log(debug::Category::TypeChecker, "Enum constructor '{}.{}' -> {}", diagnostics::describe_type(context, enum_id), variant->name, diagnostics::describe_type(context, enum_id));
  return enum_id;
}

TypeId TypeChecker::check_call(hir::CallExpression &node) {
  debug::Trace::log(debug::Category::TypeChecker, "Checking call with {} arguments", node.arguments.size());

  // Enum constructors are a semantic case of CallExpression, not FunctionTypes.
  auto &callee_expression = hir_.expressions.get(node.callee);
  if (auto *member = std::get_if<hir::MemberAccessExpression>(&callee_expression)) {
    const TypeId base_type = check_expression(member->base);
    if (!base_type.is_valid()) return TypeId::invalid();

    const auto &base = context.get_env().types.get(base_type);
    if (base.kind == TypeKind::Enum) return check_enum_constructor(node, *member, base_type);
  }

  const TypeId callee = check_expression(node.callee);
  if (!callee.is_valid()) return TypeId::invalid();

  const auto &base = context.get_env().types.get(callee);
  if (base.kind != TypeKind::Function) {
    diagnostics::report_invalid_type(context, node.info.slice, "called expression is not a function");
    return TypeId::invalid();
  }

  const auto &function = static_cast<const FunctionType &>(base);

  // Keep the source location of each explicit generic argument available
  // while checking the specialized value arguments.
  std::vector<SourceSlice> expected_type_slices(node.arguments.size(), node.info.slice);
  if (auto *generic_application = std::get_if<hir::GenericApplicationExpression>(&callee_expression)) {
    const TypeId generic_callee = check_expression(generic_application->expression);
    if (generic_callee.is_valid()) {
      const auto &generic_callee_type = context.get_env().types.get(generic_callee);
      if (generic_callee_type.kind == TypeKind::Function) {
        const auto &generic_function = static_cast<const FunctionType &>(generic_callee_type);
        std::vector<SourceSlice> generic_argument_slices;
        generic_argument_slices.reserve(generic_application->arguments.size());

        for (hir::TypeExprId argument : generic_application->arguments) {
          generic_argument_slices.push_back(std::visit([](const auto &type) { return type.info.slice; }, hir_.types.get(argument)));
        }

        auto find_generic_source = [&](auto &&self, TypeId pattern) -> SourceSlice {
          for (size_t i = 0; i < generic_function.generic_parameters.size(); ++i) {
            if (pattern == generic_function.generic_parameters[i] && i < generic_argument_slices.size()) { return generic_argument_slices[i]; }
          }

          const auto &pattern_type = context.get_env().types.get(pattern);
          if (pattern_type.kind != TypeKind::GenericInstance) return SourceSlice::EMPTY;

          const auto &instance = static_cast<const GenericInstanceType &>(pattern_type);
          for (TypeId argument : instance.arguments) {
            SourceSlice source = self(self, argument);
            if (source.end.offset > source.begin.offset) return source;
          }
          return SourceSlice::EMPTY;
        };

        for (size_t i = 0; i < expected_type_slices.size() && i < generic_function.params.size(); ++i) {
          const SourceSlice source = find_generic_source(find_generic_source, generic_function.params[i]);
          if (source.end.offset > source.begin.offset) expected_type_slices[i] = source;
        }
      }
    }
  }

  if (function.params.size() != node.arguments.size()) {
    diagnostics::report_invalid_type(context, node.info.slice, "wrong number of function arguments");
    return TypeId::invalid();
  }

  // Infer generic arguments from value arguments before checking them against
  // the specialized parameter types. Otherwise T is treated as a concrete type
  // and calls such as identity(10) incorrectly report T != int.
  std::vector<TypeId> generic_arguments(function.generic_parameters.size(), TypeId::invalid());
  std::vector<TypeId> actual_argument_types;
  if (!function.generic_parameters.empty()) {
    actual_argument_types.reserve(node.arguments.size());
    auto infer = [&](auto &&self, TypeId pattern, TypeId actual) -> bool {
      for (size_t i = 0; i < function.generic_parameters.size(); ++i) {
        if (pattern != function.generic_parameters[i]) continue;
        if (!generic_arguments[i].is_valid()) {
          generic_arguments[i] = actual;
          return true;
        }
        return is_same_type(generic_arguments[i], actual);
      }

      const auto &pattern_type = context.get_env().types.get(pattern);
      if (pattern_type.kind == TypeKind::GenericInstance) {
        const auto &pattern_instance = static_cast<const GenericInstanceType &>(pattern_type);
        const auto &actual_type = context.get_env().types.get(actual);
        if (actual_type.kind != TypeKind::GenericInstance) return false;

        const auto &actual_instance = static_cast<const GenericInstanceType &>(actual_type);
        if (pattern_instance.constructor != actual_instance.constructor || pattern_instance.arguments.size() != actual_instance.arguments.size()) return false;

        for (size_t i = 0; i < pattern_instance.arguments.size(); ++i)
          if (!self(self, pattern_instance.arguments[i], actual_instance.arguments[i])) return false;
        return true;
      }

      return is_assignable(pattern, actual);
    };

    for (size_t i = 0; i < node.arguments.size(); ++i) {
      const TypeId actual = check_expression(node.arguments[i]);
      if (!actual.is_valid()) return TypeId::invalid();
      actual_argument_types.push_back(actual);

      if (!infer(infer, function.params[i], actual)) {
        diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.arguments[i])), function.params[i], actual, expected_type_slices[i]);
        return TypeId::invalid();
      }
    }

    for (size_t i = 0; i < generic_arguments.size(); ++i) {
      if (!generic_arguments[i].is_valid()) {
        diagnostics::report_invalid_type(context, node.info.slice, "could not infer generic argument " + std::to_string(i + 1));
        return TypeId::invalid();
      }
    }
  }

  std::vector<TypeId> parameter_types;
  parameter_types.reserve(function.params.size());
  for (TypeId parameter : function.params) {
    TypeId specialized = function.generic_parameters.empty() ? parameter : substitute_generic_type(parameter, function.generic_parameters, generic_arguments);
    if (!specialized.is_valid()) return TypeId::invalid();
    parameter_types.push_back(specialized);
  }

  const TypeId return_type = function.generic_parameters.empty() ? function.return_type : substitute_generic_type(function.return_type, function.generic_parameters, generic_arguments);
  if (!return_type.is_valid()) return TypeId::invalid();

  for (size_t i = 0; i < node.arguments.size(); ++i) {
    debug::Trace::log(debug::Category::TypeChecker, "Argument {} expects {}", i, diagnostics::describe_type(context, parameter_types[i]));

    if (!function.generic_parameters.empty()) {
      if (!is_assignable(parameter_types[i], actual_argument_types[i])) {
        diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.arguments[i])), parameter_types[i], actual_argument_types[i], expected_type_slices[i]);
        return TypeId::invalid();
      }
      continue;
    }

    const TypeId actual = check_expression(node.arguments[i], ExpectedType{parameter_types[i], expected_type_slices[i]});
    if (!actual.is_valid() || !is_assignable(parameter_types[i], actual)) return TypeId::invalid();
  }

  debug::Trace::log(debug::Category::TypeChecker, "Call result -> {}", diagnostics::describe_type(context, return_type));
  return return_type;
}

TypeId TypeChecker::check_if(hir::IfExpression &node, ExpectedType expected) {
  TypeId condition = check_expression(node.condition, ExpectedType{context.get_env().builtins.bool_type, node.info.slice});
  if (!condition.is_valid()) return TypeId::invalid();
  TypeId then_type = check_expression(node.then_branch, expected);
  if (!then_type.is_valid()) return TypeId::invalid();
  if (!node.else_branch.is_valid()) {
    if (!is_same_type(then_type, context.get_env().builtins.void_type)) {
      diagnostics::report_type_mismatch(context, std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.then_branch)), context.get_env().builtins.void_type, then_type, node.info.slice);
      return TypeId::invalid();
    }
    return context.get_env().builtins.void_type;
  }
  TypeId else_type = check_expression(node.else_branch, expected);
  if (!else_type.is_valid()) return TypeId::invalid();
  if (expected.is_valid()) return expected.type;
  if (is_assignable(then_type, else_type)) return then_type;
  if (is_assignable(else_type, then_type)) return else_type;
  diagnostics::report_type_mismatch(context,node.info.slice, then_type, else_type, node.info.slice);
  return TypeId::invalid();
}

TypeId TypeChecker::check_block(hir::BlockExpression &node, ExpectedType expected) {
  for (const auto &item : node.items) {
    std::visit(
        [this](auto id) {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            check_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            check_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            check_expression(id);
        },
        item.value);
  }
  TypeId result = node.value.is_valid() ? check_expression(node.value, expected) : context.get_env().builtins.void_type;
  node.type = result;
  return result;
}

TypeId TypeChecker::check_array(hir::ArrayLiteral &node, ExpectedType expected) {
  TypeId element_type = TypeId::invalid();
  if (expected.is_valid()) {
    const auto &base = context.get_env().types.get(expected.type);
    if (base.kind == TypeKind::GenericInstance) {
      const auto &instance = static_cast<const GenericInstanceType &>(base);
      if (instance.constructor == context.get_env().constructors.array_constructor && instance.arguments.size() == 1) element_type = instance.arguments.front();
    }
  }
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
  TypeId structure_type = expected.is_valid() ? expected.type : resolve_type(node.type_expression);
  if (!structure_type.is_valid()) return TypeId::invalid();
  const auto &base = context.get_env().types.get(structure_type);
  if (base.kind != TypeKind::Struct) {
    diagnostics::report_invalid_type(context, node.info.slice, "struct literal requires a struct type");
    return TypeId::invalid();
  }
  const auto &structure = static_cast<const StructType &>(base);
  for (const auto &field : node.fields) {
    TypeId field_type = structure.get_member(field.name.text);
    if (!field_type.is_valid()) {
      diagnostics::report_invalid_type(context, field.info.slice, "struct has no field '" + field.name.text + "'");
      return TypeId::invalid();
    }
    TypeId actual = check_expression(field.value, ExpectedType{field_type, field.info.slice});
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

FlowResult TypeChecker::analyze_flow_statement(hir::StmtId id) {
  if (!id.is_valid()) return {};
  return std::visit(
      [this](auto &node) -> FlowResult {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::ReturnStatement>)
          return {.falls_through = false, .returns = true, .diverges = false};
        else if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
          return analyze_flow_expression(node.expression);
        return {};
      },
      hir_.statements.get(id));
}

FlowResult TypeChecker::analyze_flow_block(hir::BlockExpression &node) {
  FlowResult flow;
  auto append = [&flow](FlowResult next) {
    flow.returns |= next.returns;
    flow.diverges |= next.diverges;
    if (flow.falls_through && next.falls_through &&
        flow.missing_return_slice.end.offset <= flow.missing_return_slice.begin.offset) {
      flow.missing_return_slice = next.missing_return_slice;
    }
    flow.falls_through &= next.falls_through;
  };
  for (const auto &item : node.items) {
    SourceSlice slice = std::visit(
        [this](auto id) -> SourceSlice {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            return std::visit([](const auto &n) { return n.info.slice; }, hir_.declarations.get(id));
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            return std::visit([](const auto &n) { return n.info.slice; }, hir_.statements.get(id));
          else
            return std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(id));
        },
        item.value);
    if (!flow.falls_through) {
      diagnostics::report_unreachable_code(context, slice);
      continue;
    }
    append(std::visit(
        [this](auto id) -> FlowResult {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::StmtId>)
            return analyze_flow_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            return analyze_flow_expression(id);
          else
            return {};
        },
        item.value));
  }
  if (node.value.is_valid()) {
    SourceSlice slice = std::visit([](const auto &n) { return n.info.slice; }, hir_.expressions.get(node.value));
    if (!flow.falls_through)
      diagnostics::report_unreachable_code(context, slice);
    else
      append(analyze_flow_expression(node.value));
  }
  return flow;
}

FlowResult TypeChecker::analyze_flow_expression(hir::ExprId id) {
  if (!id.is_valid()) return {};
  auto &expression = hir_.expressions.get(id);
  if (auto *conditional = std::get_if<hir::IfExpression>(&expression)) {
    FlowResult then_flow = analyze_flow_expression(conditional->then_branch);
    FlowResult else_flow = conditional->else_branch.is_valid()
                               ? analyze_flow_expression(conditional->else_branch)
                               : FlowResult{};

    FlowResult result{
        .falls_through = then_flow.falls_through || else_flow.falls_through,
        .returns = then_flow.returns || else_flow.returns,
        .diverges = then_flow.diverges || else_flow.diverges,
    };

    auto expression_slice = [this](hir::ExprId branch) {
      return std::visit([](const auto &node) { return node.info.slice; }, hir_.expressions.get(branch));
    };
    auto has_slice = [](SourceSlice slice) {
      return slice.end.offset > slice.begin.offset;
    };

    if (!conditional->else_branch.is_valid() && result.falls_through) {
      // Without an else branch, the condition-false path always reaches the
      // next statement, even when the then branch returns.
      result.missing_return_slice = conditional->keyword_slice;
    } else if (then_flow.falls_through) {
      result.missing_return_slice = has_slice(then_flow.missing_return_slice)
                                        ? then_flow.missing_return_slice
                                        : expression_slice(conditional->then_branch);
    } else if (else_flow.falls_through) {
      result.missing_return_slice = has_slice(else_flow.missing_return_slice)
                                        ? else_flow.missing_return_slice
                                        : expression_slice(conditional->else_branch);
    }

    return result;
  }
  if (auto *loop = std::get_if<hir::WhileExpression>(&expression)) {
    FlowResult body = analyze_flow_expression(loop->body);
    auto *condition = std::get_if<hir::BooleanLiteral>(&hir_.expressions.get(loop->condition));
    if (condition && !condition->value) return {};
    if (condition && condition->value) return {.falls_through = false, .returns = body.returns, .diverges = body.diverges || body.falls_through};
    return {.falls_through = true, .returns = body.returns, .diverges = body.diverges};
  }
  if (auto *block = std::get_if<hir::BlockExpression>(&expression)) return analyze_flow_block(*block);
  if (auto *match = std::get_if<hir::MatchExpression>(&expression)) {
    FlowResult result;
    for (const auto &arm : match->arms) {
      FlowResult arm_flow = analyze_flow_expression(arm.body);
      result.returns |= arm_flow.returns;
      result.diverges |= arm_flow.diverges;
    }
    result.falls_through = true; // Match exhaustiveness is not implemented yet.
    return result;
  }
  TypeId type = std::visit([](const auto &n) { return n.type; }, expression);
  if (type.is_valid() && context.get_env().types.get(type).kind == TypeKind::Never) return {.falls_through = false, .returns = false, .diverges = true};
  return {};
}

} // namespace celestia::semantic
