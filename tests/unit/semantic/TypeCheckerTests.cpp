#include "TestCompilation.hpp"

#include "celestia/diagnostic/Diagnostic.hpp"

#include <gtest/gtest.h>

#include <variant>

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

  const auto &diagnostic = diagnostics.front();

  EXPECT_EQ(diagnostic.code, diagnostic::DiagnosticCode::TypeMismatch);
  EXPECT_EQ(diagnostic.severity, diagnostic::Severity::Error);
  EXPECT_EQ(diagnostic.primary_slice.begin.line, 4u);

  ASSERT_EQ(diagnostic.labels.size(), 2u);

  EXPECT_EQ(diagnostic.labels[0].code, diagnostic::LabelCode::ExpectedType);
  EXPECT_EQ(diagnostic.labels[1].code, diagnostic::LabelCode::FoundType);

  ASSERT_EQ(diagnostic.labels[0].arguments.size(), 1u);
  ASSERT_EQ(diagnostic.labels[1].arguments.size(), 1u);

  const auto *expected_type =
      std::get_if<celestia::semantic::TypeId>(&diagnostic.labels[0].arguments[0]);
  const auto *found_type =
      std::get_if<celestia::semantic::TypeId>(&diagnostic.labels[1].arguments[0]);

  ASSERT_NE(expected_type, nullptr);
  ASSERT_NE(found_type, nullptr);

  EXPECT_EQ(compilation.environment().types.get(*expected_type).to_string(), "Int");
  EXPECT_EQ(compilation.environment().types.get(*found_type).to_string(), "String");
}
