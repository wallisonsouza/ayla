#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include "debug/Trace.hpp"

namespace celestia::semantic::diagnostics {

inline std::string describe_type(SemanticContext &context, TypeId id) {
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
    const auto &parameter = static_cast<const GenericParameterType &>(type);
    return context.get_env().symbols.get(parameter.symbol).name;
  }
  if (type.kind == TypeKind::GenericDefinition) {
    const auto &generic = static_cast<const GenericDeclarationType &>(type);
    return context.get_env().symbols.get(generic.symbol).name;
  }
  if (type.kind == TypeKind::Reference) {
    const auto &reference = static_cast<const ReferenceType &>(type);
    return std::string(reference.is_mutable ? "&mut " : "&") + describe_type(context, reference.target);
  }
  if (type.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(type);
    std::string result = describe_type(context, instance.constructor) + "<";
    for (size_t i = 0; i < instance.arguments.size(); ++i) {
      if (i) result += ", ";
      result += describe_type(context, instance.arguments[i]);
    }
    return result + ">";
  }
  return type.to_string();
}

inline void report_type_mismatch(SemanticContext &context, SourceSlice actual_slice, TypeId expected, TypeId actual, SourceSlice expected_slice) {
  debug::Trace::log(debug::Category::TypeChecker, "Type mismatch: expected {}, found {}", describe_type(context, expected), describe_type(context, actual));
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

inline void report_invalid_binary(SemanticContext &context, SourceSlice slice, SourceSlice lhs_slice, SourceSlice rhs_slice, BinaryOperation operation, TypeId lhs, TypeId rhs) {

  debug::Trace::log(debug::Category::TypeChecker, "Invalid binary operation: {} {}", describe_type(context, lhs), describe_type(context, rhs));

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

inline void report_invalid_type(SemanticContext &context, SourceSlice slice, std::string message) {
  debug::Trace::log(debug::Category::TypeChecker, "Type error: {}", message);
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::InvalidType,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {std::move(message)},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}

inline void report_cannot_infer(SemanticContext &context, SourceSlice slice) {
  debug::Trace::log(debug::Category::TypeChecker, "Cannot infer type at source location");
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::CannotInferType,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}

inline void report_missing_return(SemanticContext &context, SourceSlice declaration_slice, SourceSlice incomplete_path_slice, SymbolId symbol) {
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::MissingReturn,
      .primary = core::source::SourceLocation{declaration_slice, &context.unit.source},
      .arguments = {symbol},
      .labels = {diagnostic::label(core::source::SourceLocation{incomplete_path_slice, &context.unit.source}, diagnostic::LabelCode::IncompleteReturnPath)},
  });
}

inline void report_unreachable_code(SemanticContext &context, SourceSlice slice) {
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Warning,
      .code = diagnostic::DiagnosticCode::UnreachableCode,
      .primary = core::source::SourceLocation{slice, &context.unit.source},
      .arguments = {},
      .labels = {diagnostic::label(core::source::SourceLocation{slice, &context.unit.source}, diagnostic::LabelCode::Location)},
  });
}

} // namespace celestia::semantic::diagnostics
