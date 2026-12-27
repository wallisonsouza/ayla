#pragma once

#include "celestia/core/token/token_stream.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"

namespace celestia::syntax {

class Panic {
public:
  static bool is_declaration_start(TokenKind kind) {
    switch (kind) {
    case TokenKind::IMPL_KEYWORD:
    case TokenKind::MODULE_KEYWORD:
    case TokenKind::IMPORT_KEYWORD:
    case TokenKind::LET_KEYWORD:
    case TokenKind::CONST_KEYWORD:
    case TokenKind::STATIC_KEYWORD:
    case TokenKind::EXTERN_KEYWORD:
    case TokenKind::EXPORT_KEYWORD:
    case TokenKind::MUT_KEYWORD: return true;

    default: return false;
    }
  }

  // Named declarations use the form: name: kind.
  // Keep the identifier untouched so parse_declaration() can parse it.
  static bool is_named_declaration_start(const core::token::TokenStream &tokens) {
    return tokens.check(TokenKind::IDENTIFIER) && tokens.check(TokenKind::COLON, 1);
  }

  static bool is_declaration_start(const core::token::TokenStream &tokens) {
    return is_declaration_start(tokens.kind()) || is_named_declaration_start(tokens);
  }

  static void synchronize_block_item(ParseContext &context) {
    auto &tokens = context.tokens();

    int parentheses = 0;
    int brackets = 0;
    int braces = 0;

    while (!tokens.is_end()) {
      const auto kind = tokens.kind();

      if (parentheses == 0 && brackets == 0 && braces == 0) {
        // These tokens belong to the enclosing block or to the next item.
        if (kind == TokenKind::CLOSE_BRACE || kind == TokenKind::UNDERSCORE) return;

        // A declaration parser may already have synchronized to the next
        // declaration. Keep that token for the next BlockItems iteration.
        if (is_declaration_start(tokens)) return;

        if (kind == TokenKind::NEW_LINE) {
          tokens.consume();
          tokens.skip_trivia();
          return;
        }
      }

      switch (kind) {
      case TokenKind::OPEN_PAREN: ++parentheses; break;

      case TokenKind::CLOSE_PAREN:
        if (parentheses > 0) --parentheses;
        break;

      case TokenKind::OPEN_BRACKET: ++brackets; break;

      case TokenKind::CLOSE_BRACKET:
        if (brackets > 0) --brackets;
        break;

      case TokenKind::OPEN_BRACE: ++braces; break;

      case TokenKind::CLOSE_BRACE:
        if (braces > 0)
          --braces;
        else
          return;
        break;

      default: break;
      }

      tokens.consume();
    }
  }

  static void synchronize_declaration(ParseContext &context) {

    auto &tokens = context.tokens();

    while (!tokens.is_end()) {
      const auto kind = tokens.kind();

      if (is_declaration_start(tokens)) return;

      if (kind == TokenKind::CLOSE_BRACE) return;

      tokens.consume();
    }
  }

  static void synchronize_delimited_list(core::token::TokenStream &tokens, TokenKind open, TokenKind close, TokenKind separator) {

    int depth = 0;

    while (!tokens.is_end()) {
      const auto kind = tokens.kind();

      if (kind == open) {
        ++depth;
        tokens.consume();
        continue;
      }

      if (kind == close) {
        if (depth == 0) return;

        --depth;
        tokens.consume();
        continue;
      }

      if (depth == 0) {
        if (kind == separator) return;

        if (is_declaration_start(tokens)) return;
      }

      tokens.consume();
    }
  }
};

} // namespace celestia::syntax