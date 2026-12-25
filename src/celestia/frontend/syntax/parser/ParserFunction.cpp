#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
#include "debug/Trace.hpp"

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
  debug::Trace::log(debug::Category::Parser, "[FunctionBody] enter token={}", static_cast<uint32_t>(tokens.kind()));

  if (!tokens.check(TokenKind::OPEN_BRACE)) {
    if (!required) return Match<ast::BlockExpression *>::ok(nullptr);

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);
    return Match<ast::BlockExpression *>::fail();
  }

  auto *body = parse_block_expression();

  if (!body) {
    debug::Trace::log(debug::Category::Parser, "[FunctionBody] block FAILED token={}", static_cast<uint32_t>(tokens.kind()));
    return Match<ast::BlockExpression *>::fail();
  }
  debug::Trace::log(debug::Category::Parser, "[FunctionBody] block OK next={}", static_cast<uint32_t>(tokens.kind()));

  return Match<ast::BlockExpression *>::ok(body);
}

// Function declaration
Match<ast::FunctionDeclaration *> Parser::parse_function_declaration(ast::GenericName *name, prefix prefixes, bool require_body) {

  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[FunctionDeclaration] enter token={}", static_cast<uint32_t>(tokens.kind()));

  if (!tokens.match(TokenKind::FUN_KEYWORD)) return Match<ast::FunctionDeclaration *>::no_match();

  tokens.skip_trivia();

  auto parameters = parse_function_parameters();

  if (!parameters.is_ok()) { return Match<ast::FunctionDeclaration *>::fail(); }

  auto return_type = parse_function_return_type();

  if (return_type.is_error()) { return Match<ast::FunctionDeclaration *>::fail(); }

  auto body = parse_function_body(require_body);

  if (body.is_error() || (require_body && !body.is_ok())) { return Match<ast::FunctionDeclaration *>::fail(); }

  auto *return_type_value = return_type.is_ok() ? return_type.value() : nullptr;

  auto *body_value = body.is_ok() ? body.value() : nullptr;

  return Match<ast::FunctionDeclaration *>::ok(context.get_ast().alloc<ast::FunctionDeclaration>(name, std::move(parameters.value()), return_type_value, body_value));
}

} // namespace celestia::syntax