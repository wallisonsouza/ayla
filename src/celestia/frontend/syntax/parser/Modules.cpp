#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/NodeCast.hpp"
#include "celestia/frontend/ast/declaration/ImportDeclaration.hpp"
#include "celestia/frontend/semantic/resolver/Trace.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"

namespace celestia::syntax {

Match<ast::ModuleDeclaration *> Parser::parse_module_declaration() {

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::MODULE_KEYWORD)) { return Match<ast::ModuleDeclaration *>::no_match(); }

  auto name_result = parse_name();

  if (name_result.is_no_match()) {

    parser::diagnostics::report_expected_identifier(context);

    return Match<ast::ModuleDeclaration *>::fail();
  }

  if (name_result.is_error()) { return Match<ast::ModuleDeclaration *>::fail(); }

  celestia::debug::Trace::log(debug::Category::Parser, "parsed module declaration '{}'", name_result.value()->get_str());

  return Match<ast::ModuleDeclaration *>::ok(context.get_ast().alloc<ast::ModuleDeclaration>(name_result.value()));
}

Match<ast::ImportDeclaration *> Parser::parse_import_declaration() {

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::IMPORT_KEYWORD)) { return Match<ast::ImportDeclaration *>::no_match(); }

  auto module_result = parse_name();

  if (!module_result.is_ok()) {

    parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);

    return Match<ast::ImportDeclaration *>::fail();
  }

  std::optional<std::string> path;

  if (tokens.match(TokenKind::FROM_KEYWORD)) {

    tokens.skip_trivia();

    auto node = parse_string_literal();

    if (node->kind == ast::NodeKind::StringLiteral) {

      auto *string = ast::as<ast::StringLiteral>(node);

      if (node) { path = string->value; }
    }
  }

  celestia::debug::Trace::log(debug::Category::Parser, "parsed import declaration '{}'", module_result.value()->get_str());

  return Match<ast::ImportDeclaration *>::ok(context.get_ast().alloc<ast::ImportDeclaration>(module_result.value(), std::move(path)));
}
} // namespace celestia::syntax