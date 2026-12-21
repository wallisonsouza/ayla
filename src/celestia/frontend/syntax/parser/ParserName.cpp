
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/names/Qualified.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"

namespace celestia::syntax {

Match<celestia::ast::NameNode *> Parser::parse_name() {

  auto &tokens = context.tokens();

  auto first = parse_identifier();

  if (first.is_no_match()) return Match<celestia::ast::NameNode *>::no_match();

  if (first.is_error()) return Match<celestia::ast::NameNode *>::fail();

  if (!tokens.check(TokenKind::DOT)) return Match<celestia::ast::NameNode *>::ok(first.value());

  std::vector<celestia::ast::Identifier *> parts;
  parts.push_back(first.value());

  while (tokens.match(TokenKind::DOT)) {

    auto next = parse_identifier();

    if (next.is_no_match()) {
      parser::diagnostics::report_expected_identifier(context);
      return Match<celestia::ast::NameNode *>::fail();
    }

    if (next.is_error()) return Match<celestia::ast::NameNode *>::fail();

    parts.push_back(next.value());
  }

  auto *qualified = context.get_ast().alloc<celestia::ast::QualifiedName>(std::move(parts));

  qualified->slice.begin = qualified->parts.front()->slice.begin;
  qualified->slice.end = qualified->parts.back()->slice.end;

  return Match<celestia::ast::NameNode *>::ok(qualified);
}

Match<ast::GenericName *> Parser::parse_generic_name() {

  auto name_result = parse_identifier();

  if (name_result.is_error()) { return Match<ast::GenericName *>::fail(); }

  if (name_result.is_no_match()) { return Match<ast::GenericName *>::no_match(); }

  auto *name = name_result.value();

  std::vector<ast::GenericParameter *> parameters;

  if (context.tokens().check(TokenKind::LESS)) {
    auto parameters_result = parse_generic_parameters();

    if (parameters_result.is_error()) { return Match<ast::GenericName *>::fail(); }

    if (parameters_result.is_no_match()) {
      parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);
      return Match<ast::GenericName *>::fail();
    }

    parameters = std::move(parameters_result.value());
  }

  auto *generic_name = context.get_ast().alloc<ast::GenericName>(name, std::move(parameters));

  generic_name->slice.begin = name->slice.begin;
  generic_name->slice.end = context.tokens().previous()->slice.end;

  return Match<ast::GenericName *>::ok(generic_name);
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

Match<ast::GenericName *> Parser::parse_declaration_name() {

  auto name_result = parse_identifier_name();

  if (name_result.is_error()) { return Match<ast::GenericName *>::fail(); }

  if (name_result.is_no_match()) { return Match<ast::GenericName *>::no_match(); }

  auto *name = name_result.value();

  const bool has_generic_arguments = context.tokens().check(TokenKind::LESS);
  auto generic_parameters_result = parse_generic_parameters();

  if (generic_parameters_result.is_error()) { return Match<ast::GenericName *>::fail(); }

  std::vector<ast::GenericParameter *> parameters;

  if (generic_parameters_result.is_ok()) { parameters = std::move(generic_parameters_result.value()); }

  if (has_generic_arguments && parameters.empty()) {
    parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);
    return Match<ast::GenericName *>::fail();
  }

  auto *generic_name = context.get_ast().alloc<ast::GenericName>(name, std::move(parameters));
  generic_name->slice = name->slice;

  return Match<ast::GenericName *>::ok(generic_name);
}

} // namespace celestia::syntax
