#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"

namespace celestia::syntax {

Match<ast::Statement *> Parser::parse_statement() {
  auto &tokens = context.tokens();

  if (!tokens.check(TokenKind::RETURN_KEYWORD))
    return Match<ast::Statement *>::no_match();

  const auto start = tokens.position();
  auto *statement = parse_return_statement();

  if (!statement) {
    if (tokens.position() == start)
      return Match<ast::Statement *>::no_match();

    return Match<ast::Statement *>::fail();
  }

  return Match<ast::Statement *>::ok(statement);
}

// return
celestia::ast::ReturnStatement *Parser::parse_return_statement() {
  auto &tokens = context.tokens();

  tokens.match(TokenKind::RETURN_KEYWORD);

  // return vazio
  if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::NEW_LINE)) { return context.get_ast().alloc<celestia::ast::ReturnStatement>(nullptr); }

  auto value_result = parse_expression();

  if (!value_result.is_ok()) return nullptr;

  return context.get_ast().alloc<celestia::ast::ReturnStatement>(value_result.value());
}

// exp
celestia::ast::ExpressionStatement *Parser::parse_expression_statement() {
  auto expr_result = parse_expression();

  if (!expr_result.is_ok()) return nullptr;

  return context.get_ast().alloc<celestia::ast::ExpressionStatement>(expr_result.value());
}

} // namespace celestia::syntax
