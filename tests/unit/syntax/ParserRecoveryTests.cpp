#include "../semantic/TestCompilation.hpp"

#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ModuleDeclaration.hpp"
#include "celestia/frontend/ast/expression/BlockExpression.hpp"
#include "celestia/frontend/ast/expression/IfExpression.hpp"
#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/RootNode.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string_view>

namespace {

using namespace celestia;

ast::ModuleDeclaration *first_module(const TestCompilation &compilation) {
  auto *root = compilation.root();
  if (!root || root->modules.empty()) return nullptr;
  return root->modules.front();
}

ast::FunctionDeclaration *find_function(ast::ModuleDeclaration *module, std::string_view name) {
  if (!module) return nullptr;

  for (auto *declaration : module->declarations) {
    auto *function = dynamic_cast<ast::FunctionDeclaration *>(declaration);
    if (function && function->name && function->name->get_str() == name) return function;
  }

  return nullptr;
}

std::size_t count_variables(const ast::BlockExpression *block) {
  if (!block) return 0;

  return static_cast<std::size_t>(std::count_if(block->items.begin(), block->items.end(), [](const ast::BlockItem *item) {
    return item && item->kind == ast::NodeKind::VariableDeclaration;
  }));
}

void expect_parser_errors(const TestCompilation &compilation, std::size_t count) {
  const auto &diagnostics = compilation.diagnostics();

  ASSERT_EQ(diagnostics.size(), count);
  for (const auto &diagnostic : diagnostics) {
    EXPECT_EQ(diagnostic.severity, diagnostic::Severity::Error);
    EXPECT_EQ(diagnostic.code, diagnostic::DiagnosticCode::Expected);
  }
}

} // namespace

TEST(ParserRecovery, RecoversAtNextModuleDeclaration) {
  TestCompilation compilation(R"(
module PanicRecovery

first: fun() {
    let before = 10
}

let : Int = 20

second: fun() {
    let middle = 30
}

third: fun() {
    let after = 40
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 1);

  auto *module = first_module(compilation);
  ASSERT_NE(module, nullptr);

  EXPECT_NE(find_function(module, "first"), nullptr);
  EXPECT_NE(find_function(module, "second"), nullptr);
  EXPECT_NE(find_function(module, "third"), nullptr);
}

TEST(ParserRecovery, RecoversInsideBlockAndPreservesFollowingItems) {
  TestCompilation compilation(R"(
module BlockRecovery

main: fun() {
    let before = 10
    let : Int = 20
    let after = 30
    return before + after
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 1);

  auto *function = find_function(first_module(compilation), "main");
  ASSERT_NE(function, nullptr);
  ASSERT_NE(function->body, nullptr);

  EXPECT_EQ(count_variables(function->body), 2u);
  ASSERT_FALSE(function->body->items.empty());
  EXPECT_EQ(function->body->items.back()->kind, ast::NodeKind::ReturnStatement);
}

TEST(ParserRecovery, ReportsEachIndependentErrorWithoutCascading) {
  TestCompilation compilation(R"(
module MultipleRecovery

main: fun() {
    let before = 10
    let : Int = 20
    let middle = 30
    let missing_type:
    let after = 40
    return before + middle + after
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 2);

  auto *function = find_function(first_module(compilation), "main");
  ASSERT_NE(function, nullptr);
  ASSERT_NE(function->body, nullptr);

  EXPECT_EQ(count_variables(function->body), 3u);
  ASSERT_FALSE(function->body->items.empty());
  EXPECT_EQ(function->body->items.back()->kind, ast::NodeKind::ReturnStatement);
}

TEST(ParserRecovery, LeavesClosingBraceForBlockParser) {
  TestCompilation compilation(R"(
module EndOfBlockRecovery

main: fun() {
    let before = 10
    let : Int = 20
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 1);

  auto *function = find_function(first_module(compilation), "main");
  ASSERT_NE(function, nullptr);
  ASSERT_NE(function->body, nullptr);

  EXPECT_EQ(count_variables(function->body), 1u);
}

TEST(ParserRecovery, TerminatesAtEndOfFile) {
  TestCompilation compilation(R"(
module EndOfFileRecovery

main: fun() {
    let : Int = 20
)");

  compilation.run_parser();

  ASSERT_NE(compilation.root(), nullptr);
  ASSERT_FALSE(compilation.diagnostics().empty());
  EXPECT_LE(compilation.diagnostics().size(), 2u);
}

TEST(ParserRecovery, RecoversAfterMissingInitializer) {
  TestCompilation compilation(R"(
module MissingInitializerRecovery

main: fun() {
    let broken =
    let after = 20
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 1);

  auto *function = find_function(first_module(compilation), "main");
  ASSERT_NE(function, nullptr);
  ASSERT_NE(function->body, nullptr);

  EXPECT_EQ(count_variables(function->body), 1u);
}

TEST(ParserRecovery, RecoversAfterMissingType) {
  TestCompilation compilation(R"(
module MissingTypeRecovery

main: fun() {
    let broken:
    let after = 20
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 1);

  auto *function = find_function(first_module(compilation), "main");
  ASSERT_NE(function, nullptr);
  ASSERT_NE(function->body, nullptr);

  EXPECT_EQ(count_variables(function->body), 1u);
}

TEST(ParserRecovery, RecoversInsideNestedBlockWithoutLosingOuterItems) {
  TestCompilation compilation(R"(
module NestedBlockRecovery

main: fun() {
    if true {
        let : Int = 10
        let inner = 20
    }

    let outer = 30
}
)");

  compilation.run_parser();

  expect_parser_errors(compilation, 1);

  auto *function = find_function(first_module(compilation), "main");
  ASSERT_NE(function, nullptr);
  ASSERT_NE(function->body, nullptr);

  ASSERT_FALSE(function->body->items.empty());

  auto *statement = dynamic_cast<ast::ExpressionStatement *>(function->body->items.front());
  ASSERT_NE(statement, nullptr);

  auto *conditional = dynamic_cast<ast::IfExpression *>(statement->expression);
  ASSERT_NE(conditional, nullptr);

  auto *inner_block = dynamic_cast<ast::BlockExpression *>(conditional->then_block);
  ASSERT_NE(inner_block, nullptr);

  EXPECT_EQ(count_variables(inner_block), 1u);
  EXPECT_EQ(count_variables(function->body), 1u);
}
