#include "celestia/frontend/ast/expression/ArrayLiteral.hpp"
#include "celestia/frontend/ast/expression/BoolLiteral.hpp"
#include "celestia/frontend/ast/expression/NullLiteral.hpp"
#include "celestia/frontend/ast/expression/NumberLiteral.hpp"
#include "celestia/frontend/ast/expression/StringLiteral.hpp"
#include "celestia/frontend/ast/expression/StructLiteral.hpp"
#include "celestia/frontend/ast/types/NamedType.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"

namespace celestia::syntax {

Parser::ExpressionResult Parser::parse_null_literal() {
  auto *literal = context.tokens().match(TokenKind::NULL_LITERAL);

  if (!literal) { return ExpressionResult::no_match(); }

  auto *node = context.get_ast().alloc<ast::NullLiteral>();
  node->slice = literal->slice;

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_number_literal() {

  auto *token = context.tokens().match(TokenKind::NUMBER_LITERAL);

  if (!token) return ExpressionResult::no_match();

  auto text = context.source().buffer.get_text(token->slice.get_span());

  auto *node = context.get_ast().alloc<ast::NumberLiteral>(text);

  node->slice = token->slice;

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_string_literal() {

  auto *token = context.tokens().match(TokenKind::STRING_LITERAL);

  if (!token) return ExpressionResult::no_match();

  auto text = context.source().buffer.get_text(token->slice.get_span());

  auto *node = context.get_ast().alloc<ast::StringLiteral>(text);

  node->slice = token->slice;

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_bool_literal() {

  auto &tokens = context.tokens();

  if (!tokens.check(TokenKind::TRUE) && !tokens.check(TokenKind::FALSE)) { return ExpressionResult::no_match(); }

  auto *token = tokens.consume();

  const bool value = token->desc->kind == TokenKind::TRUE;

  auto *node = context.get_ast().alloc<ast::BoolLiteral>(value);

  node->slice = token->slice;

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_struct_literal(ast::Type *type) {
  auto &tokens = context.tokens();

  if (!tokens.check(TokenKind::OPEN_BRACE)) { return ExpressionResult::no_match(); }

  tokens.add_checkpoint();

  tokens.consume(); // {

  tokens.skip_trivia();

  const bool empty_struct = tokens.check(TokenKind::CLOSE_BRACE);

  const bool has_field = tokens.check(TokenKind::IDENTIFIER) && tokens.check(TokenKind::COLON, 1);

  tokens.rollback_checkpoint();

  if (!empty_struct && !has_field) { return ExpressionResult::no_match(); }

  auto *open = tokens.match(TokenKind::OPEN_BRACE);

  std::vector<ast::StructField *> fields;

  tokens.skip_trivia();

  while (!tokens.check(TokenKind::CLOSE_BRACE) && !tokens.is_end()) {
    auto field_name_result = parse_identifier();

    if (!field_name_result.is_ok()) { return ExpressionResult::fail(); }

    auto *field_name = field_name_result.value();

    if (!tokens.match(TokenKind::COLON)) { return ExpressionResult::fail(); }

    auto value_result = parse_expression();

    if (!value_result.is_ok()) { return ExpressionResult::fail(); }

    fields.push_back(context.get_ast().alloc<ast::StructField>(field_name, value_result.value()));

    tokens.skip_trivia();

    if (tokens.match(TokenKind::COMMA)) {
      tokens.skip_trivia();
      continue;
    }

    if (tokens.check(TokenKind::CLOSE_BRACE)) { break; }

    if (tokens.check(TokenKind::IDENTIFIER)) { continue; }

    return ExpressionResult::fail();
  }

  auto *close = tokens.match(TokenKind::CLOSE_BRACE);

  if (!close) { return ExpressionResult::fail(); }

  auto *node = context.get_ast().alloc<ast::StructLiteral>(type, std::move(fields));

  node->slice.begin = open->slice.begin;
  node->slice.end = close->slice.end;

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_object_literal(ast::Type *type) { return ExpressionResult::fail(); }

Parser::ExpressionResult Parser::parse_array_literal() {

  auto &tokens = context.tokens();

  auto *open = tokens.match(TokenKind::OPEN_BRACKET);

  if (!open) return ExpressionResult::no_match();

  std::vector<ast::Expression *> elements;

  tokens.skip_trivia();

  // Array vazio.
  if (auto *close = tokens.match(TokenKind::CLOSE_BRACKET)) {

    auto *node = context.get_ast().alloc<ast::ArrayLiteral>(std::move(elements));

    node->slice.begin = open->slice.begin;
    node->slice.end = close->slice.end;

    return ExpressionResult::ok(node);
  }

  while (!tokens.is_end()) {

    auto element_result = parse_expression();

    if (!element_result.is_ok()) return ExpressionResult::fail();

    elements.push_back(element_result.value());

    tokens.skip_trivia();

    if (tokens.match(TokenKind::COMMA)) {

      tokens.skip_trivia();

      // Trailing comma.
      if (tokens.check(TokenKind::CLOSE_BRACKET)) break;

      continue;
    }

    if (!tokens.check(TokenKind::CLOSE_BRACKET)) return ExpressionResult::fail();

    break;
  }

  auto *close = tokens.match(TokenKind::CLOSE_BRACKET);

  if (!close) return ExpressionResult::fail();

  auto *node = context.get_ast().alloc<ast::ArrayLiteral>(std::move(elements));

  node->slice.begin = open->slice.begin;
  node->slice.end = close->slice.end;

  return ExpressionResult::ok(node);
}

} // namespace celestia::syntax