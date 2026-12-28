
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/names/Path.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"

namespace celestia::syntax {

Match<celestia::ast::NameNode *> Parser::parse_name() {

  auto &tokens = context.tokens();

  auto first = parse_identifier();

  if (first.is_no_match()) return Match<celestia::ast::NameNode *>::no_match();

  if (first.is_error()) return Match<celestia::ast::NameNode *>::fail();

  if (!tokens.check(TokenKind::DOUBLE_COLON)) return Match<celestia::ast::NameNode *>::ok(first.value());

  std::vector<celestia::ast::Identifier *> parts;
  parts.push_back(first.value());

  while (tokens.match(TokenKind::DOUBLE_COLON)) {

    auto next = parse_identifier();

    if (next.is_no_match()) {
      parser::diagnostics::report_expected_identifier(context);
      return Match<celestia::ast::NameNode *>::fail();
    }

    if (next.is_error()) return Match<celestia::ast::NameNode *>::fail();

    parts.push_back(next.value());
  }

  auto *qualified = context.get_ast().alloc<celestia::ast::Path>(std::move(parts));

  qualified->slice.begin = qualified->segments.front()->slice.begin;
  qualified->slice.end = qualified->segments.back()->slice.end;

  return Match<celestia::ast::NameNode *>::ok(qualified);
}

Match<celestia::ast::Identifier *> Parser::parse_identifier() {

  auto &tokens = context.tokens();

  auto *token = tokens.match(TokenKind::IDENTIFIER);

  if (!token) { return Match<celestia::ast::Identifier *>::no_match(); }

  auto text = context.source().buffer.get_text(token->slice.get_span());

  auto *node = context.get_ast().alloc<celestia::ast::Identifier>(text);

  node->slice = token->slice;

  return Match<celestia::ast::Identifier *>::ok(node);
}

Match<ast::Identifier *> Parser::parse_identifier_name() {

  auto result = parse_name();

  if (result.is_error()) { return Match<ast::Identifier *>::fail(); }

  if (result.is_no_match()) { return Match<ast::Identifier *>::no_match(); }

  auto *name = result.value();

  if (name->kind != ast::NodeKind::Identifier) { return Match<ast::Identifier *>::no_match(); }

  return Match<ast::Identifier *>::ok(static_cast<ast::Identifier *>(name));
}

Match<ast::Identifier *> Parser::parse_declaration_name() {
  return parse_identifier_name();
}

} // namespace celestia::syntax
