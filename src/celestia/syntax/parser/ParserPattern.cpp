#include "celestia/ast/expression/BoolLiteral.hpp"
#include "celestia/ast/expression/NullLiteral.hpp"
#include "celestia/ast/expression/NumberLiteral.hpp"
#include "celestia/ast/expression/StringLiteral.hpp"
#include "celestia/ast/names/Qualified.hpp"
#include "celestia/ast/patterns/NamedPatternNode.hpp"
#include "celestia/syntax/parser/Parser.hpp"

#include <cctype>
#include <string>

namespace celestia::syntax {

Match<ast::PatternNode *> Parser::parse_pattern() {
  auto &tokens = context.tokens();
  const bool mutable_binding = tokens.match(TokenKind::MUT_KEYWORD) != nullptr;
  auto *current = tokens.current();

  if (!current)
    return Match<ast::PatternNode *>::no_match();

  // Wildcard: _
  if (auto *token = tokens.match(TokenKind::UNDERSCORE)) {
    if (mutable_binding) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }
    auto *pattern = context.get_ast().alloc<ast::WildcardPattern>();
    pattern->slice = token->slice;
    return Match<ast::PatternNode *>::ok(pattern);
  }

  // Literal patterns: numbers, strings, booleans and null.
  ast::Expression *literal = nullptr;

  switch (tokens.kind()) {
  case TokenKind::NUMBER_LITERAL:
  case TokenKind::STRING_LITERAL:
  case TokenKind::TRUE:
  case TokenKind::FALSE:
    literal = parse_literal_expression();
    break;

  case TokenKind::MINUS:
    // Negative numeric patterns, for example -1.
    if (tokens.check(TokenKind::NUMBER_LITERAL, 1))
      literal = parse_unary_expression();
    break;

  case TokenKind::NULL_LITERAL: {
    auto *token = tokens.consume();
    auto *node = context.get_ast().alloc<ast::NullLiteral>();
    node->slice = token->slice;
    literal = node;
    break;
  }

  default:
    break;
  }

  if (literal) {
    if (mutable_binding) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }
    auto *pattern = context.get_ast().alloc<ast::LiteralPattern>(literal);
    pattern->slice = literal->slice;
    return Match<ast::PatternNode *>::ok(pattern);
  }

  if (tokens.kind() != TokenKind::IDENTIFIER)
    return Match<ast::PatternNode *>::no_match();

  auto name_result = parse_identifier();

  if (name_result.is_error())
    return Match<ast::PatternNode *>::fail();

  if (name_result.is_no_match())
    return Match<ast::PatternNode *>::no_match();

  auto *name = name_result.value();

  // Qualified enum variant: Option.Some(value)
  if (tokens.check(TokenKind::DOT)) {
    if (mutable_binding) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }
    return upcast<ast::PatternNode>(parse_enum_variant_pattern(name));
  }

  // Constructor pattern: Some(value), or a nullary variant such as None.
  // The language currently distinguishes bare bindings from bare variants
  // by the conventional uppercase initial used for type/variant names.
  const bool starts_uppercase =
      !name->str.empty() &&
      std::isupper(static_cast<unsigned char>(name->str.front()));

  if (tokens.check(TokenKind::OPEN_PAREN) || starts_uppercase) {
    if (mutable_binding) {
      parser::diagnostics::report_expected_pattern(context);
      return Match<ast::PatternNode *>::fail();
    }
    return upcast<ast::PatternNode>(parse_enum_variant_pattern(name));
  }

  auto result = parse_named_pattern(name);
  if (result.is_ok()) result.value()->is_mutable = mutable_binding;
  return upcast<ast::PatternNode>(std::move(result));
}

Match<ast::NamedPattern *> Parser::parse_named_pattern(ast::Identifier *name) {
  auto &tokens = context.tokens();

  ast::Type *type = nullptr;

  if (tokens.match(TokenKind::COLON)) {
    auto type_result = parse_type();

    if (type_result.is_error())
      return Match<ast::NamedPattern *>::fail();

    if (type_result.is_no_match()) {
      parser::diagnostics::report_expected_type(context);
      return Match<ast::NamedPattern *>::fail();
    }

    type = type_result.value();
  } else {
    auto type_result = speculate([&] { return parse_type(); });

    if (type_result.is_ok()) {
      parser::diagnostics::report_missing_pattern_colon(context);
      return Match<ast::NamedPattern *>::fail();
    }
  }

  auto *pattern = context.get_ast().alloc<ast::NamedPattern>(name, type);
  pattern->slice = name->slice;

  if (type)
    pattern->slice.extend_to(type->slice);

  return Match<ast::NamedPattern *>::ok(pattern);
}

Match<ast::EnumVariantPattern *>
Parser::parse_enum_variant_pattern(ast::Identifier *first) {
  auto &tokens = context.tokens();

  std::vector<ast::Identifier *> parts;
  parts.push_back(first);

  while (tokens.match(TokenKind::DOT)) {
    auto result = parse_identifier();

    if (result.is_error())
      return Match<ast::EnumVariantPattern *>::fail();

    if (result.is_no_match()) {
      parser::diagnostics::report_expected_identifier(context);
      return Match<ast::EnumVariantPattern *>::fail();
    }

    parts.push_back(result.value());
  }

  auto *name = context.get_ast().alloc<ast::QualifiedName>(std::move(parts));
  name->slice.begin = name->parts.front()->slice.begin;
  name->slice.end = name->parts.back()->slice.end;

  std::vector<ast::PatternNode *> arguments;

  if (tokens.match(TokenKind::OPEN_PAREN)) {
    tokens.skip_trivia();

    if (!tokens.match(TokenKind::CLOSE_PAREN)) {
      bool closed = false;

      while (!tokens.is_end()) {
        auto argument = parse_pattern();

        if (argument.is_error() || argument.is_no_match()) {
          parser::diagnostics::report_expected_pattern(context);
          return Match<ast::EnumVariantPattern *>::fail();
        }

        arguments.push_back(argument.value());
        tokens.skip_trivia();

        if (tokens.match(TokenKind::CLOSE_PAREN)) {
          closed = true;
          break;
        }

        if (!tokens.match(TokenKind::COMMA)) {
          parser::diagnostics::report_expected(context, TokenKind::COMMA);
          return Match<ast::EnumVariantPattern *>::fail();
        }

        tokens.skip_trivia();

        // Trailing comma.
        if (tokens.match(TokenKind::CLOSE_PAREN)) {
          closed = true;
          break;
        }
      }

      if (!closed) {
        parser::diagnostics::report_expected(context, TokenKind::CLOSE_PAREN);
        return Match<ast::EnumVariantPattern *>::fail();
      }
    }
  }

  auto *pattern =
      context.get_ast().alloc<ast::EnumVariantPattern>(name, std::move(arguments));

  pattern->slice = name->slice;

  if (auto *previous = tokens.previous())
    pattern->slice.extend_to(previous->slice);

  return Match<ast::EnumVariantPattern *>::ok(pattern);
}

} // namespace celestia::syntax
