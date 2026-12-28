#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"

namespace celestia::syntax {

Match<ast::Statement *> Parser::parse_statement() {
  auto break_result = upcast<ast::Statement>(parse_break_statement());
  if (!break_result.is_no_match()) return break_result;

  auto continue_result = upcast<ast::Statement>(parse_continue_statement());
  if (!continue_result.is_no_match()) return continue_result;

  auto return_result = upcast<ast::Statement>(parse_return_statement());
  if (!return_result.is_no_match()) return return_result;

  return upcast<ast::Statement>(parse_expression_statement());
}

Match<ast::BreakStatement *> Parser::parse_break_statement() {
  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::BREAK_KEYWORD)) { return Match<ast::BreakStatement *>::no_match(); }

  return Match<ast::BreakStatement *>::ok(context.get_ast().alloc<ast::BreakStatement>());
}

Match<ast::ContinueStatement *> Parser::parse_continue_statement() {
  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::CONTINUE_KEYWORD)) { return Match<ast::ContinueStatement *>::no_match(); }

  return Match<ast::ContinueStatement *>::ok(context.get_ast().alloc<ast::ContinueStatement>());
}

Match<ast::ReturnStatement *> Parser::parse_return_statement() {
  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::RETURN_KEYWORD)) { return Match<ast::ReturnStatement *>::no_match(); }

  tokens.skip_trivia();

  if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::NEW_LINE) || tokens.is_end()) {
    return Match<ast::ReturnStatement *>::ok(context.get_ast().alloc<ast::ReturnStatement>(nullptr));
  }

  auto expression_result = parse_expression();

  if (!expression_result.is_ok()) { return Match<ast::ReturnStatement *>::fail(); }

  return Match<ast::ReturnStatement *>::ok(context.get_ast().alloc<ast::ReturnStatement>(expression_result.value()));
}

Match<ast::ExpressionStatement *> Parser::parse_expression_statement() {
  return parse_expression().map([&](ast::Expression *expression) { return context.get_ast().alloc<ast::ExpressionStatement>(expression); });
}

} // namespace celestia::syntax