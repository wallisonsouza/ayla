
#pragma once

#include "celestia/core/operators/BinaryOperation.hpp"
#include "celestia/core/token/Location.hpp"
#include "celestia/core/token/Token.hpp"
#include "celestia/core/token/TokenKind.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace core::source { struct Source; }

namespace diagnostic {

//--------------------------------------------------
// Diagnostic code
//--------------------------------------------------

enum class DiagnosticCode : std::uint32_t {
  None = 0,

  // Lexer
  InvalidCharacter,
  InvalidEscapeSequence,
  UnterminatedString,
  UnterminatedComment,

  // Parser
  Expected,
  Unexpected,
  UnexpectedEOF,

  // Resolver
  UndefinedSymbol,
  UnknownModule,
  RedefinedSymbol,
  RedefinedField,
  ShadowedSymbol,
  UnknownType,
  NotAType,
  UnknownGeneric,
  InvalidGenericArity,

  // Type checker
  TypeMismatch,
  InvalidBinaryOperation,
  CannotInferType,
  InvalidType,
  InvalidAssignment,
  InvalidConversion,
};

//--------------------------------------------------
// Expected
//--------------------------------------------------

enum class ExpectedKind {
  Identifier,
  Expression,
  Statement,
  Pattern,
  Type,
  Declaration,
};

enum class ExpectedPosition {
  Before,
  After,
};

using ExpectedValue = std::variant<TokenKind, ExpectedKind>;

struct Expected {
  ExpectedValue value;
  ExpectedPosition position;
};

//--------------------------------------------------
// Operation
//--------------------------------------------------

struct BinaryOperandTypes {
  celestia::semantic::TypeId lhs;
  celestia::semantic::TypeId rhs;
};

//--------------------------------------------------
// Diagnostic arguments
//--------------------------------------------------

using Argument = std::variant<std::string, Token *, Expected, BinaryOperation, BinaryOperandTypes, celestia::semantic::TypeId, celestia::semantic::SymbolId>;

//--------------------------------------------------
// Label
//--------------------------------------------------

enum class LabelCode {
  None,

  ExpectedType,
  FoundType,
  Location,
  ExpectedHere,

  LeftOperand,
  RightOperand,
  BinaryOperator,

  PreviousDeclaration,
  ConflictingDeclaration,
};

struct Label {
  SourceSlice slice;
  LabelCode code;
  std::vector<Argument> arguments;
  const core::source::Source *source = nullptr;
};

//--------------------------------------------------
// Severity
//--------------------------------------------------

enum class Severity {
  Error,
  Warning,
};

//--------------------------------------------------
// Diagnostic
//--------------------------------------------------

struct Diagnostic {
  Severity severity;
  DiagnosticCode code;

  SourceSlice primary_slice;

  std::vector<Argument> arguments;
  std::vector<Label> labels;
};

//--------------------------------------------------
// Label helpers
//--------------------------------------------------

inline Label label(SourceSlice slice, LabelCode code, const core::source::Source *source = nullptr) {
  return {
      .slice = slice,
      .code = code,
      .arguments = {},
      .source = source,
  };
}

inline Label label(SourceSlice slice, LabelCode code, std::vector<Argument> arguments,
                    const core::source::Source *source = nullptr) {
  return {
      .slice = slice,
      .code = code,
      .arguments = std::move(arguments),
      .source = source,
  };
}

} // namespace diagnostic
