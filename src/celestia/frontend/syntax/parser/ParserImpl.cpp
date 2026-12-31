#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ImplementationDeclaration.hpp"
#include "celestia/frontend/ast/types/Type.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"

namespace celestia::syntax {

Match<ast::Type *> Parser::parse_impl_target() {

  auto result = parse_type();

  if (result.is_error() || result.is_no_match()) {
    parser::diagnostics::report_expected_type(context);
    return Match<ast::Type *>::fail();
  }

  return Match<ast::Type *>::ok(result.value());
}

Match<std::vector<ast::FunctionDeclaration *>> Parser::parse_impl_members() {

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::OPEN_BRACE)) {
    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);
    return Match<std::vector<ast::FunctionDeclaration *>>::fail();
  }

  std::vector<ast::FunctionDeclaration *> members;

  bool closed = false;

  while (!tokens.is_end()) {

    tokens.skip_trivia();

    if (tokens.match(TokenKind::CLOSE_BRACE)) {
      closed = true;
      break;
    }

    auto name_result = parse_identifier_name();

    if (name_result.is_error()) { return Match<std::vector<ast::FunctionDeclaration *>>::fail(); }

    if (name_result.is_no_match()) {
      parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);
      return Match<std::vector<ast::FunctionDeclaration *>>::fail();
    }

    auto *member_name = name_result.value();

    tokens.skip_trivia();

    if (!tokens.match(TokenKind::COLON)) {
      parser::diagnostics::report_expected(context, TokenKind::COLON);
      return Match<std::vector<ast::FunctionDeclaration *>>::fail();
    }

    tokens.skip_trivia();

    auto function_result = parse_function_declaration(member_name, {}, true, true);

    if (function_result.is_error() || function_result.is_no_match()) {
      parser::diagnostics::report_expected(context, TokenKind::FUN_KEYWORD);
      return Match<std::vector<ast::FunctionDeclaration *>>::fail();
    }

    members.push_back(function_result.value());
  }

  if (!closed) {
    parser::diagnostics::report_expected(context, TokenKind::CLOSE_BRACE);
    return Match<std::vector<ast::FunctionDeclaration *>>::fail();
  }

  return Match<std::vector<ast::FunctionDeclaration *>>::ok(std::move(members));
}

Match<ast::ImplDeclaration *> Parser::parse_impl_declaration(prefix prefixes) {
  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::IMPL_KEYWORD)) return Match<ast::ImplDeclaration *>::no_match();

  tokens.skip_trivia();

  auto generic_result = parse_generic_parameters();
  if (generic_result.is_error()) return Match<ast::ImplDeclaration *>::fail();

  tokens.skip_trivia();

  auto capability_result = parse_type();
  if (capability_result.is_error() || capability_result.is_no_match()) {
    parser::diagnostics::report_expected_type(context);
    return Match<ast::ImplDeclaration *>::fail();
  }

  tokens.skip_trivia();

  auto target_result = parse_impl_target();
  if (target_result.is_error()) return Match<ast::ImplDeclaration *>::fail();

  auto members_result = parse_impl_members();
  if (members_result.is_error()) return Match<ast::ImplDeclaration *>::fail();

  return Match<ast::ImplDeclaration *>::ok(
      context.get_ast().alloc<ast::ImplDeclaration>(std::move(generic_result.value()), target_result.value(), capability_result.value(), std::move(members_result.value())));
}

} // namespace celestia::syntax