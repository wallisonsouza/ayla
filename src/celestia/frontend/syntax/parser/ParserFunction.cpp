#include "celestia/core/token/TokenKind.hpp"
#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
namespace celestia::syntax {

// Function parameters
Match<std::vector<ast::PatternNode *>> Parser::parse_function_parameters() {

  auto &tokens = context.tokens();

  if (!tokens.check(TokenKind::OPEN_PAREN)) {
    parser::diagnostics::report_expected(context, TokenKind::OPEN_PAREN);
    return Match<std::vector<ast::PatternNode *>>::fail();
  }

  return parse_delimited_list<ast::PatternNode *>(context, TokenKind::OPEN_PAREN, TokenKind::CLOSE_PAREN, TokenKind::COMMA, [&]() -> Match<ast::PatternNode *> {
    auto result = parse_pattern();

    if (result.is_error()) return Match<ast::PatternNode *>::fail();

    if (result.is_no_match()) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }

    return result;
  });
}

// Function return type
Match<ast::Type *> Parser::parse_function_return_type() {

  auto &tokens = context.tokens();

  if (tokens.match(TokenKind::ARROW)) {
    auto result = parse_type();

    if (result.is_error()) return Match<ast::Type *>::fail();

    if (result.is_no_match()) {
      parser::diagnostics::report_expected_type(context);
      return Match<ast::Type *>::fail();
    }

    return result;
  }

  auto result = speculate([&] { return parse_type(); });

  if (result.is_error()) return Match<ast::Type *>::fail();

  if (result.is_ok()) {
    parser::diagnostics::report_missing_return_arrow(context);
    return Match<ast::Type *>::fail();
  }

  return Match<ast::Type *>::ok(nullptr);
}

// Function body
Match<ast::BlockExpression *> Parser::parse_function_body(bool required) {
  auto &tokens = context.tokens();

  

  if (!tokens.check(TokenKind::OPEN_BRACE)) {
    if (!required) { return Match<ast::BlockExpression *>::ok(nullptr); }

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);
    return Match<ast::BlockExpression *>::fail();
  }

  auto result = parse_block_expression();

  return result.map([](ast::Expression *expression) { return static_cast<ast::BlockExpression *>(expression); });
}
// Function declaration
Match<ast::FunctionDeclaration *> Parser::parse_function_declaration(ast::Identifier *name, prefix prefixes, bool require_body) {

  auto &tokens = context.tokens();

  

  if (!tokens.match(TokenKind::FUN_KEYWORD)) return Match<ast::FunctionDeclaration *>::no_match();

  tokens.skip_trivia();

  auto generic_parameters = parse_generic_parameters();
  if (generic_parameters.is_error()) return Match<ast::FunctionDeclaration *>::fail();

  tokens.skip_trivia();

  auto parameters = parse_function_parameters();

  if (!parameters.is_ok()) { return Match<ast::FunctionDeclaration *>::fail(); }

  auto return_type = parse_function_return_type();

  if (return_type.is_error()) { return Match<ast::FunctionDeclaration *>::fail(); }

  auto body = parse_function_body(require_body);

  if (body.is_error() || (require_body && !body.is_ok())) { return Match<ast::FunctionDeclaration *>::fail(); }

  auto *return_type_value = return_type.is_ok() ? return_type.value() : nullptr;

  auto *body_value = body.is_ok() ? body.value() : nullptr;

  return Match<ast::FunctionDeclaration *>::ok(context.get_ast().alloc<ast::FunctionDeclaration>(name, generic_parameters.is_ok() ? std::move(generic_parameters.value()) : std::vector<ast::GenericParameter *>{}, std::move(parameters.value()), return_type_value, body_value));
}

} // namespace celestia::syntax