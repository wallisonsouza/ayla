#include "celestia/frontend/semantic/checker/TypeChecker.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include <type_traits>
#include <variant>

namespace celestia::semantic {

TypeId TypeChecker::resolve_type(hir::TypeExprId id) {
  if (!id.is_valid()) return TypeId::invalid();

  TypeId result = std::visit(
      [this](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedType>) {
          if (!node.symbol.is_valid()) {
            diagnostics::report_invalid_type(context, node.info.slice, "named type has not been resolved");
            return TypeId::invalid();
          }
          TypeId type = context.get_env().symbols.get(node.symbol).type;
          if (!type.is_valid()) diagnostics::report_invalid_type(context, node.info.slice, "symbol '" + node.path.get_str() + "' is not a type");
          node.type = type;
          return type;
        } else if constexpr (std::is_same_v<T, hir::GenericType>) {
          if (!node.symbol.is_valid()) {
            diagnostics::report_invalid_type(context, node.info.slice, "generic type has not been resolved");
            return TypeId::invalid();
          }
          TypeId constructor = context.get_env().symbols.get(node.symbol).type;
          if (!constructor.is_valid()) {
            diagnostics::report_invalid_type(context, node.info.slice, "generic symbol '" + node.path.get_str() + "' has no type");
            return TypeId::invalid();
          }
          const auto &base = context.get_env().types.get(constructor);
          if (base.kind != TypeKind::GenericDefinition) {
            diagnostics::report_invalid_type(context, node.info.slice, "type '" + node.path.get_str() + "' is not generic");
            return TypeId::invalid();
          }
          const auto &generic = static_cast<const GenericDeclarationType &>(base);
          if (generic.arity != node.arguments.size()) {
            diagnostics::report_invalid_type(context, node.info.slice, "wrong number of generic type arguments");
            return TypeId::invalid();
          }
          std::vector<TypeId> arguments;
          for (auto argument : node.arguments) {
            TypeId type = resolve_type(argument);
            if (!type.is_valid()) return TypeId::invalid();
            arguments.push_back(type);
          }
          node.type = context.get_env().types.get_or_create_generic_instance(constructor, arguments);
          return node.type;
        } else if constexpr (std::is_same_v<T, hir::ReferenceType>) {
          const TypeId target = resolve_type(node.target);
          if (!target.is_valid()) return TypeId::invalid();
          node.type = context.get_env().types.get_or_create_reference(target, node.is_mutable);
          return node.type;
        } else if constexpr (std::is_same_v<T, hir::FunctionType>) {
          diagnostics::report_invalid_type(context, node.info.slice, "function type expressions are not yet supported by the type manager");
          return TypeId::invalid();
        }
        return TypeId::invalid();
      },
      hir_.types.get(id));
  return result;
}

TypeId TypeChecker::check_expected(TypeId actual, ExpectedType expected, SourceSlice actual_slice) {
  if (!expected.is_valid() || is_assignable(expected.type, actual)) return actual;
  diagnostics::report_type_mismatch(context, actual_slice, expected.type, actual, expected.slice);
  return TypeId::invalid();
}

bool TypeChecker::is_same_type(TypeId lhs, TypeId rhs) const { return lhs.is_valid() && rhs.is_valid() && lhs == rhs; }

bool TypeChecker::is_assignable(TypeId target, TypeId source) const {
  if (!target.is_valid() || !source.is_valid()) return false;
  if (target == source) return true;
  const auto &target_type = context.get_env().types.get(target);
  const auto &source_type = context.get_env().types.get(source);
  if (target_type.kind == TypeKind::GenericInstance && source_type.kind == TypeKind::GenericInstance) {
    const auto &t = static_cast<const GenericInstanceType &>(target_type);
    const auto &s = static_cast<const GenericInstanceType &>(source_type);
    if (t.constructor != s.constructor || t.arguments.size() != s.arguments.size()) return false;
    for (size_t i = 0; i < t.arguments.size(); ++i)
      if (!is_assignable(t.arguments[i], s.arguments[i])) return false;
    return true;
  }
  return false;
}

TypeId TypeChecker::binary_result_type(BinaryOperation operation, TypeId lhs, TypeId rhs) const {
  if (!lhs.is_valid() || !rhs.is_valid()) return TypeId::invalid();
  const auto bool_type = context.get_env().builtins.bool_type;
  switch (operation) {
  case BinaryOperation::Add:
  case BinaryOperation::Subtract:
  case BinaryOperation::Multiply:
  case BinaryOperation::Divide:
  case BinaryOperation::Modulo: return is_same_type(lhs, rhs) ? lhs : TypeId::invalid();
  case BinaryOperation::And:
  case BinaryOperation::Or: return is_same_type(lhs, bool_type) && is_same_type(rhs, bool_type) ? bool_type : TypeId::invalid();
  case BinaryOperation::Equal:
  case BinaryOperation::NotEqual:
  case BinaryOperation::Less:
  case BinaryOperation::LessEqual:
  case BinaryOperation::Greater:
  case BinaryOperation::GreaterEqual: return is_same_type(lhs, rhs) ? bool_type : TypeId::invalid();
  case BinaryOperation::Assign: return is_assignable(lhs, rhs) ? lhs : TypeId::invalid();
  }
  return TypeId::invalid();
}

void TypeChecker::set_type(hir::ExprId id, TypeId type) {
  if (!id.is_valid()) return;
  std::visit([type](auto &node) { node.type = type; }, hir_.expressions.get(id));
}

void TypeChecker::set_type(hir::PatternId id, TypeId type) {
  if (!id.is_valid()) return;
  std::visit(
      [type](auto &node) {
        if constexpr (requires { node.type = type; }) node.type = type;
      },
      hir_.patterns.get(id));
}

void TypeChecker::set_type(hir::TypeExprId id, TypeId type) {
  if (!id.is_valid()) return;
  std::visit(
      [type](auto &node) {
        if constexpr (requires { node.type = type; }) node.type = type;
      },
      hir_.types.get(id));
}

} // namespace celestia::semantic
