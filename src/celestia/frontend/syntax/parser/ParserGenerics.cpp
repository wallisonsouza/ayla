#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"

namespace celestia::syntax {

Match<std::vector<ast::GenericParameter *>> Parser::parse_generic_parameters() {
  auto result = parse_delimited_list<ast::GenericParameter *>(context, TokenKind::LESS, TokenKind::GREATER, TokenKind::COMMA, [&]() -> Match<ast::GenericParameter *> {
    auto name_result = parse_identifier_name();

    if (name_result.is_error()) { return Match<ast::GenericParameter *>::fail(); }

    if (name_result.is_no_match()) {
      parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);
      return Match<ast::GenericParameter *>::fail();
    }

    auto *name = name_result.value();

    auto constraints_result = parse_generic_constraints();

    if (constraints_result.is_error()) { return Match<ast::GenericParameter *>::fail(); }

    std::vector<ast::Type *> constraints;

    if (constraints_result.is_ok()) { constraints = std::move(constraints_result.value()); }

    return Match<ast::GenericParameter *>::ok(context.get_ast().alloc<ast::GenericParameter>(name, std::move(constraints)));
  });

  if (result.is_error()) { return Match<std::vector<ast::GenericParameter *>>::fail(); }

  if (result.is_no_match()) { return Match<std::vector<ast::GenericParameter *>>::no_match(); }

  return Match<std::vector<ast::GenericParameter *>>::ok(std::move(result.value()));
}

Match<std::vector<ast::Type *>> Parser::parse_generic_constraints() {
  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::COLON)) { return Match<std::vector<ast::Type *>>::no_match(); }

  tokens.skip_trivia();

  auto result = parse_delimited_list<ast::Type *>(context, TokenKind::OPEN_BRACE, TokenKind::CLOSE_BRACE, TokenKind::COMMA, [&]() -> Match<ast::Type *> { return parse_type(); });

  if (result.is_error()) { return Match<std::vector<ast::Type *>>::fail(); }

  if (result.is_no_match()) {
    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);
    return Match<std::vector<ast::Type *>>::fail();
  }

  return Match<std::vector<ast::Type *>>::ok(std::move(result.value()));
}
} // namespace celestia::syntax