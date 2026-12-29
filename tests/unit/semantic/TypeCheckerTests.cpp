#include "TestCompilation.hpp"

#include "celestia/diagnostic/Diagnostic.hpp"

#include <gtest/gtest.h>

#include <variant>

namespace {

void expect_error(const TestCompilation &compilation, size_t index, diagnostic::DiagnosticCode code, std::uint32_t line) {
  const auto &diagnostics = compilation.diagnostics();
  ASSERT_GT(diagnostics.size(), index);

  const auto &diagnostic = diagnostics[index];
  EXPECT_EQ(diagnostic.code, code);
  EXPECT_EQ(diagnostic.severity, diagnostic::Severity::Error);
  EXPECT_EQ(diagnostic.primary.slice.begin.line, line);
}

void expect_type_label(TestCompilation &compilation, const diagnostic::Label &label, diagnostic::LabelCode code, std::string_view expected_type) {
  EXPECT_EQ(label.code, code);
  ASSERT_EQ(label.arguments.size(), 1u);

  const auto *type = std::get_if<celestia::semantic::TypeId>(&label.arguments.front());

  ASSERT_NE(type, nullptr);

  EXPECT_EQ(compilation.environment().types.get(*type).to_string(), expected_type);
}

} // namespace

TEST(TypeChecker, ReportsTypeMismatch) {
  TestCompilation compilation(R"(module main

main: fun() -> Int {
    let value: Int = "hello"
    return value
}
)");

  compilation.run_typechecker();

  const auto &diagnostics = compilation.diagnostics();

  ASSERT_EQ(diagnostics.size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::TypeMismatch, 4u);

  const auto &diagnostic = diagnostics.front();
  ASSERT_EQ(diagnostic.labels.size(), 2u);

  expect_type_label(compilation, diagnostic.labels[0], diagnostic::LabelCode::ExpectedType, "int");
  expect_type_label(compilation, diagnostic.labels[1], diagnostic::LabelCode::FoundType, "string");
}

TEST(TypeChecker, ReportsReturnTypeMismatch) {
  TestCompilation compilation(R"(module main

main: fun() -> Int {
    return "hello"
}
)");

  compilation.run_typechecker();

  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::TypeMismatch, 4u);

  const auto &diagnostic = compilation.diagnostics().front();
  ASSERT_EQ(diagnostic.labels.size(), 2u);
  expect_type_label(compilation, diagnostic.labels[0], diagnostic::LabelCode::ExpectedType, "int");
  expect_type_label(compilation, diagnostic.labels[1], diagnostic::LabelCode::FoundType, "string");
}

TEST(TypeChecker, ReportsFunctionArgumentTypeMismatch) {
  TestCompilation compilation(R"(module main

consume: fun(value: Int) {
}

main: fun() {
    consume("hello")
}
)");

  compilation.run_typechecker();

  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::TypeMismatch, 7u);

  const auto &diagnostic = compilation.diagnostics().front();
  ASSERT_EQ(diagnostic.labels.size(), 2u);
  expect_type_label(compilation, diagnostic.labels[0], diagnostic::LabelCode::ExpectedType, "int");
  expect_type_label(compilation, diagnostic.labels[1], diagnostic::LabelCode::FoundType, "string");
}

TEST(TypeChecker, ReportsInvalidBinaryOperation) {
  TestCompilation compilation(R"(module main

main: fun() {
    let value = 10 + "hello"
}
)");

  compilation.run_typechecker();

  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::InvalidBinaryOperation, 4u);

  const auto &diagnostic = compilation.diagnostics().front();
  ASSERT_EQ(diagnostic.labels.size(), 3u);
  EXPECT_EQ(diagnostic.labels[0].code, diagnostic::LabelCode::LeftOperand);
  EXPECT_EQ(diagnostic.labels[1].code, diagnostic::LabelCode::BinaryOperator);
  EXPECT_EQ(diagnostic.labels[2].code, diagnostic::LabelCode::RightOperand);
  EXPECT_LT(diagnostic.labels[0].location.slice.begin.offset, diagnostic.labels[1].location.slice.begin.offset);
  EXPECT_LT(diagnostic.labels[1].location.slice.begin.offset, diagnostic.labels[2].location.slice.begin.offset);
}

TEST(TypeChecker, ReportsCannotInferEmptyArrayType) {
  TestCompilation compilation(R"(module main

main: fun() {
    let values = []
}
)");

  compilation.run_typechecker();

  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::CannotInferType, 4u);
}

TEST(TypeChecker, ReportsNullWithoutExpectedType) {
  TestCompilation compilation(R"(module main

main: fun() {
    let value = null
}
)");

  compilation.run_typechecker();

  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::InvalidType, 4u);
}


TEST(TypeChecker, ReportsMissingReturnWhenIfHasNoElse) {
  TestCompilation compilation(R"(module main

example: fun(condition: Bool) -> Int {
    if condition {
        return 10
    }
}
)");
  compilation.run_typechecker();
  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  expect_error(compilation, 0, diagnostic::DiagnosticCode::MissingReturn, 3u);
  const auto &diagnostic = compilation.diagnostics().front();
  EXPECT_EQ(diagnostic.primary.slice.begin.column, 1u);
  EXPECT_EQ(diagnostic.primary.slice.end.offset - diagnostic.primary.slice.begin.offset, 7u);
  ASSERT_EQ(diagnostic.arguments.size(), 1u);
  ASSERT_EQ(std::get<std::string>(diagnostic.arguments.front()), "example");
}

TEST(TypeChecker, AcceptsReturnFromBothIfBranches) {
  TestCompilation compilation(R"(module main

example: fun(condition: Bool) -> Int {
    if condition {
        return 10
    } else {
        return 20
    }
}
)");
  compilation.run_typechecker();
  EXPECT_TRUE(compilation.diagnostics().empty());
}

TEST(TypeChecker, ReportsUnreachableCodeAfterReturn) {
  TestCompilation compilation(R"(module main

example: fun() -> Int {
    return 10
    let value = 20
}
)");
  compilation.run_typechecker();
  ASSERT_EQ(compilation.diagnostics().size(), 1u);
  const auto &diagnostic = compilation.diagnostics().front();
  EXPECT_EQ(diagnostic.code, diagnostic::DiagnosticCode::UnreachableCode);
  EXPECT_EQ(diagnostic.severity, diagnostic::Severity::Warning);
  EXPECT_EQ(diagnostic.primary.slice.begin.line, 5u);
}


TEST(TypeChecker, SupportsGenericDeclarationsThroughSharedWrapper) {
  TestCompilation compilation(R"(module main

Box: struct<T> {
    value: T
}

Option: enum<T> {
    Some(T),
    None
}

identity: fun<T>(value: T) -> Option<T> {
    return Option<T>.Some(value)
}

main: fun() {
    let box = Box<Int> { value: 10 }
    let number = box.value
    let a = Option<Int>.Some(number)
    let b = Option<String>.None
    let c = identity<Int>(42)
    let d = identity(43)
}
)");

  compilation.run_typechecker();
  EXPECT_TRUE(compilation.diagnostics().empty());
}
