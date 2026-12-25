#pragma once

#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/statements/StatementNode.hpp"
#include "celestia/frontend/ast/types/Type.hpp"
#include "celestia/frontend/syntax/parser/Match.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
#include "celestia/frontend/syntax/parser/ParserDiagnostics.hpp"

namespace celestia::syntax {

using prefix = std::vector<ast::DeclarationPrefix *>;
using identifier_ptr = ast::Identifier *;

class ParseContext;

class ExpressionParser;

class Parser {

  using ParserExpressionResult = Match<ast::Expression *>;
  using ParserStatementResult = Match<ast::Statement *>;

public:
  explicit Parser(ParseContext &context);
  ~Parser();

  void run();

  ast::RootNode *parse_root();
  ast::ModuleDeclaration *parse_explicit_module();
  void parse_module_body(ast::ModuleDeclaration *module);
  ast::ModuleDeclaration *create_implicit_module();
  std::vector<ast::DeclarationPrefix *> parse_prefixes();

  // names
  Match<celestia::ast::Identifier *> parse_identifier();
  // Match<ast::QualifiedName *> parse_qualified_name();
  Match<ast::Identifier *> parse_identifier_name();
  Match<std::vector<ast::GenericParameter *>> parse_generic_parameters();
  Match<std::vector<ast::Type *>> parse_generic_constraints();
  Match<celestia::ast::NameNode *> parse_name();

  // types
  Match<ast::Type *> parse_type();

  Match<ast::GenericType *> parse_generic_type(ast::NameNode *name);

  Match<ast::NamedType *> parse_named_type();

  Match<ast::FunctionType *> parse_function_type();

  // declarations
  Match<ast::Declaration *> parse_declaration();

  Match<ast::ModuleDeclaration *> parse_module_declaration();

  Match<ast::ImportDeclaration *> parse_import_declaration();

  Match<ast::GenericName *> parse_declaration_name();

  Match<ast::VariableDeclaration *> parse_variable_declaration(std::vector<ast::DeclarationPrefix *> prefixes);

  Match<ast::EnumVariantDeclaration *> parse_enum_variant();

  Match<ast::GenericName *> parse_generic_name();

  Match<ast::Type *> parse_impl_target();
  Match<std::vector<ast::FunctionDeclaration *>> parse_impl_members();
  Match<ast::ImplDeclaration *> parse_impl_declaration(prefix prefixes);

  Match<ast::EnumDeclaration *> parse_enum_declaration(ast::GenericName *name, prefix prefixes);

  Match<std::vector<ast::PatternNode *>> parse_function_parameters();

  Match<ast::Type *> parse_function_return_type();

  Match<ast::BlockExpression *> parse_function_body(bool required);

  Match<ast::FunctionDeclaration *> parse_function_declaration(ast::GenericName *name, prefix prefixes, bool require_body = true);

  Match<ast::Declaration *> parse_capability_member(prefix prefixes);

  Match<ast::CapabilityDeclaration *> parse_capability_declaration(ast::GenericName *name, prefix prefixes);

  Match<ast::StructDeclaration *> parse_struct_declaration(ast::GenericName *name, prefix prefixes);

  Match<ast::TypeDeclaration *> parse_type_declaration(ast::GenericName *name, prefix prefixes);

  Match<ast::Declaration *> named(prefix prefixes);

  Match<ast::FieldDeclaration *> parse_field_declaration();

  // statements
  Match<ast::Statement *> parse_statement();
  Match<ast::ReturnStatement *> parse_return_statement();
  Match<ast::ExpressionStatement *> parse_expression_statement();

  // patterns
  Match<ast::PatternNode *> parse_pattern();
  Match<ast::EnumVariantPattern *> parse_enum_variant_pattern(ast::Identifier *first);
  Match<ast::NamedPattern *> parse_named_pattern(ast::Identifier *name);

  // expressions

private:
  ast::Expression *parse_assignment(ast::Expression *);
  std::optional<std::vector<ast::Type *>> parse_type_arguments();
  ast::Expression *parse_generic_application(ast::Expression *expression);
  ast::Expression *parse_binary_expression(int, ast::Expression *);

  ast::Expression *parse_unary_expression();

  ast::Expression *parse_postfix_expression();

  ast::Expression *parse_primary_expression();

  ast::Expression *parse_match_expression();
  ast::BlockExpression *parse_block_expression();

  Match<std::vector<ast::BlockItem *>> parse_block_items();
  void synchronize_block_item();

  ParserExpressionResult parse_expression();
  ParserExpressionResult parse_struct_literal(celestia::ast::Identifier *name);
  ParserExpressionResult parse_number_literal();
  ParserExpressionResult parse_array_literal();
  ParserExpressionResult parse_string_literal();
  ParserExpressionResult parse_bool_literal();
  ParserExpressionResult parse_object_literal();
  ast::Expression *parse_if_expression();
  ast::WhileExpression *parse_while_expression();

  ast::Expression *parse_grouped_expression();

  ast::Expression *parse_member_access(ast::Expression *);

  ast::Expression *parse_index_access(ast::Expression *);

  ast::CallExpressionNode *parse_call(celestia::ast::Expression *callee);

  ast::Expression *parse_identifier_expression();

  static bool is_declaration_start(TokenKind kind) {
    switch (kind) {
    case TokenKind::FUN_KEYWORD:
    case TokenKind::STRUCT_KEYWORD:
    case TokenKind::CAP_KEYWORD:
    case TokenKind::IMPL_KEYWORD:
    case TokenKind::TYPE_KEYWORD:
    case TokenKind::MODULE_KEYWORD:
    case TokenKind::IMPORT_KEYWORD:
    case TokenKind::LET_KEYWORD:
    case TokenKind::CONST_KEYWORD: return true;

    default: return false;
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

        if (is_declaration_start(kind)) return;
      }

      tokens.consume();
    }
  }

  void synchronize_declaration() {

    auto &tokens = context.tokens();

    while (!tokens.is_end()) {
      const auto kind = tokens.kind();

      if (is_declaration_start(kind)) return;

      if (kind == TokenKind::CLOSE_BRACE) return;

      tokens.consume();
    }
  }

  template <typename Base, typename Derived> Match<Base *> upcast(Match<Derived *> result) {
    if (result.is_error()) return Match<Base *>::fail();

    if (result.is_no_match()) return Match<Base *>::no_match();

    return Match<Base *>::ok(result.value());
  }

  template <typename T, typename Parser> Match<std::vector<T>> parse_delimited_list(ParseContext &context, TokenKind open, TokenKind close, TokenKind separator, Parser &&parse_element) {

    auto &tokens = context.tokens();
    std::vector<T> elements;

    if (!tokens.match(open)) return Match<std::vector<T>>::no_match();

    tokens.skip_trivia();

    if (tokens.match(close)) return Match<std::vector<T>>::ok(std::move(elements));

    while (!tokens.is_end()) {

      auto result = parse_element();

      if (result.is_error()) return Match<std::vector<T>>::fail();

      if (result.is_no_match()) return Match<std::vector<T>>::fail();

      elements.push_back(result.value());

      tokens.skip_trivia();

      if (tokens.match(close)) return Match<std::vector<T>>::ok(std::move(elements));

      if (!tokens.match(separator)) {

        parser::diagnostics::report_expected(context, separator);

        return Match<std::vector<T>>::fail();
      }

      tokens.skip_trivia();

      if (tokens.match(close)) return Match<std::vector<T>>::ok(std::move(elements));
    }

    parser::diagnostics::report_expected(context, close);

    return Match<std::vector<T>>::fail();
  }

  template <typename T, typename Parser> Match<std::vector<T>> parse_delimited_items(ParseContext &context, TokenKind open, TokenKind close, Parser &&parse_element) {

    auto &tokens = context.tokens();
    std::vector<T> elements;

    if (!tokens.match(open)) return Match<std::vector<T>>::no_match();

    tokens.skip_trivia();

    if (tokens.match(close)) return Match<std::vector<T>>::ok(std::move(elements));

    while (!tokens.is_end()) {

      auto result = parse_element();

      if (result.is_error()) return Match<std::vector<T>>::fail();

      if (result.is_no_match()) return Match<std::vector<T>>::fail();

      elements.push_back(result.value());

      tokens.skip_trivia();

      if (tokens.match(TokenKind::COMMA)) {
        tokens.skip_trivia();

        if (tokens.match(close)) return Match<std::vector<T>>::ok(std::move(elements));

        continue;
      }

      if (tokens.match(close)) return Match<std::vector<T>>::ok(std::move(elements));
    }

    parser::diagnostics::report_expected(context, close);

    return Match<std::vector<T>>::fail();
  }

  template <typename Parser> auto speculate(Parser &&parser) {

    context.tokens().add_checkpoint();

    auto result = parser();

    context.tokens().rollback_checkpoint();

    return result;
  }

private:
  ParseContext &context;
};

} // namespace celestia::syntax
