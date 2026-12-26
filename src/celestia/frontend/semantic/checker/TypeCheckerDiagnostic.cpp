#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include "debug/Trace.hpp"

namespace celestia::semantic {

void TypeChecker::report_type_mismatch(SourceSlice actual_slice, TypeId expected, TypeId actual, SourceSlice expected_slice) {
  debug::Trace::log(debug::Category::TypeChecker, "Type mismatch: expected {}, found {}", describe_type(expected), describe_type(actual));
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::TypeMismatch,
      .primary = core::source::SourceLocation{actual_slice, &context.unit.source},
      .arguments = {},
      .labels =
          {
              diagnostic::label(core::source::SourceLocation{expected_slice, &context.unit.source}, diagnostic::LabelCode::ExpectedType, {expected}),
              diagnostic::label(core::source::SourceLocation{actual_slice, &context.unit.source}, diagnostic::LabelCode::FoundType, {actual}),
          },
  });
}

void TypeChecker::report_invalid_binary(SourceSlice slice, SourceSlice lhs_slice, SourceSlice rhs_slice, BinaryOperation operation, TypeId lhs, TypeId rhs) {

  debug::Trace::log(debug::Category::TypeChecker, "Invalid binary operation: {} {}", describe_type(lhs), describe_type(rhs));

  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::InvalidBinaryOperation,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments =
          {
              operation,
              diagnostic::BinaryOperandTypes{lhs, rhs},
          },
      .labels =
          {
              diagnostic::label(core::source::SourceLocation{lhs_slice, &context.unit.source}, diagnostic::LabelCode::LeftOperand, {lhs}),
              diagnostic::label(core::source::SourceLocation{{lhs_slice.end, rhs_slice.begin}, &context.unit.source}, diagnostic::LabelCode::BinaryOperator,
                                {operation, diagnostic::BinaryOperandTypes{lhs, rhs}}),
              diagnostic::label(core::source::SourceLocation{rhs_slice, &context.unit.source}, diagnostic::LabelCode::RightOperand, {rhs}),
          },
  });
}

void TypeChecker::report_invalid_type(SourceSlice slice, std::string message) {
  debug::Trace::log(debug::Category::TypeChecker, "Type error: {}", message);
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::InvalidType,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {std::move(message)},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}

void TypeChecker::report_cannot_infer(SourceSlice slice) {
  debug::Trace::log(debug::Category::TypeChecker, "Cannot infer type at source location");
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::CannotInferType,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}
void TypeChecker::report_missing_return(SourceSlice slice, std::string name) {
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::MissingReturn,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {std::move(name)},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}
void TypeChecker::report_unreachable_code(SourceSlice slice) {
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Warning,
      .code = diagnostic::DiagnosticCode::UnreachableCode,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}

std::string TypeChecker::describe_type(TypeId id) const {
  if (!id.is_valid()) return "Invalid";
  const auto &type = context.get_env().types.get(id);
  if (type.kind == TypeKind::Primitive || type.kind == TypeKind::Never) return type.to_string();
  if (type.kind == TypeKind::Struct) {
    const auto &structure = static_cast<const StructType &>(type);
    return context.get_env().symbols.get(structure.symbol).name;
  }
  if (type.kind == TypeKind::Enum) {
    const auto &enum_type = static_cast<const EnumType &>(type);
    return context.get_env().symbols.get(enum_type.symbol).name;
  }
  if (type.kind == TypeKind::Function) return "Function";
  if (type.kind == TypeKind::Generic) {
    const auto &generic = static_cast<const GenericDeclarationType &>(type);
    return context.get_env().symbols.get(generic.symbol).name;
  }
  if (type.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(type);
    std::string result = describe_type(instance.constructor) + "<";
    for (size_t i = 0; i < instance.arguments.size(); ++i) {
      if (i) result += ", ";
      result += describe_type(instance.arguments[i]);
    }
    return result + ">";
  }
  return type.to_string();
}

} // namespace celestia::semantic
