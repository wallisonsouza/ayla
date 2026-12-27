
#pragma once

#include "celestia/core/source/Source.hpp"
#include "celestia/core/token/token_stream.hpp"
#include "celestia/frontend/syntax/lexer/Lexer.hpp"
#include "celestia/frontend/syntax/lexer/LexerContext.hpp"

#include <string>
#include <vector>

namespace celestia::compiler {

struct ModuleHeaderInfo {
  std::vector<std::string> modules;
  bool has_explicit_modules = false;
};

class ModuleHeaderScanner {
public:
  static ModuleHeaderInfo scan(LanguageDefinition &language, const std::filesystem::path &file) {
    core::source::Source source(file);
    core::token::TokenStream tokens;

    LexerContext lexer_context(language, source, tokens);
    Lexer lexer(lexer_context);
    lexer.tokenize();

    return scan_tokens(tokens, source);
  }

private:
  static ModuleHeaderInfo scan_tokens(core::token::TokenStream &tokens, core::source::Source &source) {
    ModuleHeaderInfo result;

    size_t brace_depth = 0;

    while (!tokens.is_end()) {
      auto *token = tokens.consume();

      if (!token) break;

      switch (token->kind()) {
      case TokenKind::COMMENT:
      case TokenKind::NEW_LINE: continue;

      case TokenKind::OPEN_BRACE: ++brace_depth; continue;

      case TokenKind::CLOSE_BRACE:
        if (brace_depth > 0) --brace_depth;
        continue;

      default: break;
      }

      // Somente declarações module no nível superior.
      if (brace_depth != 0 || token->kind() != TokenKind::MODULE_KEYWORD) { continue; }

      result.has_explicit_modules = true;

      // O Parser também exige um identificador imediatamente
      // após MODULE_KEYWORD.
      if (!tokens.check(TokenKind::IDENTIFIER)) continue;

      std::string name;
      bool valid = true;

      while (true) {
        auto *part = tokens.consume();

        if (!part || part->kind() != TokenKind::IDENTIFIER) {
          valid = false;
          break;
        }

        name += source.buffer.get_text(part->slice.get_span());

        if (!tokens.check(TokenKind::DOT)) break;

        tokens.consume();
        name += ".";

        if (!tokens.check(TokenKind::IDENTIFIER)) {
          valid = false;
          break;
        }
      }

      if (valid && !name.empty()) result.modules.push_back(std::move(name));
    }

    return result;
  }
};

} // namespace celestia::compiler
