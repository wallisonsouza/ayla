#include "celestia/core/token/TokenKind.hpp"
#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
namespace celestia::syntax {

Match<std::vector<ast::PatternNode *>> Parser::parse_function_parameters(bool allow_self) {
  auto &tokens = context.tokens();

  if (!tokens.check(TokenKind::OPEN_PAREN)) {
    parser::diagnostics::report_expected(context, TokenKind::OPEN_PAREN);
    return Match<std::vector<ast::PatternNode *>>::fail();
  }

  bool first_parameter = true;

  return parse_delimited_list<ast::PatternNode *>(context, TokenKind::OPEN_PAREN, TokenKind::CLOSE_PAREN, TokenKind::COMMA, [&]() -> Match<ast::PatternNode *> {
   
    const bool mutable_receiver = tokens.match(TokenKind::MUT_KEYWORD);
    if (mutable_receiver) tokens.skip_trivia();

    const bool by_reference = tokens.match(TokenKind::AMPERSAND);
    if (by_reference) tokens.skip_trivia();

    const bool is_receiver = tokens.check(TokenKind::SELF_KEYWORD);
    if ((by_reference || mutable_receiver) && !is_receiver) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }

    if (is_receiver && (!allow_self || !first_parameter)) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }

    Match<ast::PatternNode *> result = Match<ast::PatternNode *>::no_match();
    if (is_receiver) {
      const auto *self = tokens.current();
      tokens.match(TokenKind::SELF_KEYWORD);
      auto *pattern = context.get_ast().alloc<ast::SelfPattern>(by_reference, mutable_receiver);
      pattern->slice = self->slice;
      result = Match<ast::PatternNode *>::ok(pattern);
    } else {
      result = parse_pattern();
    }

    if (result.is_error()) return Match<ast::PatternNode *>::fail();

    if (result.is_no_match()) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }

    first_parameter = false;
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

Match<ast::FunctionDeclaration *> Parser::parse_function_declaration(ast::Identifier *name, prefix prefixes, bool require_body, bool allow_self) {

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::FUN_KEYWORD)) return Match<ast::FunctionDeclaration *>::no_match();

  tokens.skip_trivia();

  auto generic_parameters = parse_generic_parameters();
  if (generic_parameters.is_error()) return Match<ast::FunctionDeclaration *>::fail();

  tokens.skip_trivia();

  auto parameters = parse_function_parameters(allow_self);
  if (!parameters.is_ok()) return Match<ast::FunctionDeclaration *>::fail();

  auto return_type = parse_function_return_type();
  if (return_type.is_error()) return Match<ast::FunctionDeclaration *>::fail();

  tokens.skip_trivia();

  ast::BlockExpression *body = nullptr;

  if (require_body || tokens.check(TokenKind::OPEN_BRACE)) {
    auto result = parse_block_expression();

    if (!result.is_ok()) return Match<ast::FunctionDeclaration *>::fail();

    body = static_cast<ast::BlockExpression *>(result.value());
  }

  return Match<ast::FunctionDeclaration *>::ok(
      context.get_ast().alloc<ast::FunctionDeclaration>(name, generic_parameters.is_ok() ? std::move(generic_parameters.value()) : std::vector<ast::GenericParameter *>{},
                                                        std::move(parameters.value()), return_type.is_ok() ? return_type.value() : nullptr, body));
}
} // namespace celestia::syntax