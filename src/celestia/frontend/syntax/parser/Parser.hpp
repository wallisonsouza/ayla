#pragma once

#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/expression/MatchExpression.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/ast/statements/StatementNode.hpp"
#include "celestia/frontend/ast/types/ReferenceType.hpp"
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

  using ExpressionResult = Match<ast::Expression *>;
  using ParserStatementResult = Match<ast::Statement *>;
  using MatchArmResult = Match<ast::MatchArm *>;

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

  Match<ast::ReferenceType *> parse_reference_type();
  Match<ast::GenericType *> parse_generic_type(ast::NameNode *name);

  Match<ast::Type *> parse_named_type();

  Match<ast::FunctionType *> parse_function_type();

  // declarations
  Match<ast::Declaration *> parse_declaration();

  Match<ast::ModuleDeclaration *> parse_module_declaration();

  Match<ast::ImportDeclaration *> parse_import_declaration();

  Match<ast::Identifier *> parse_declaration_name();

  Match<ast::VariableDeclaration *> parse_variable_declaration(std::vector<ast::DeclarationPrefix *> prefixes);

  Match<ast::EnumVariantDeclaration *> parse_enum_variant();

  Match<ast::Type *> parse_impl_target();
  Match<std::vector<ast::FunctionDeclaration *>> parse_impl_members();
  Match<ast::ImplDeclaration *> parse_impl_declaration(prefix prefixes);

  Match<ast::EnumDeclaration *> parse_enum_declaration(ast::Identifier *name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes);

  Match<std::vector<ast::PatternNode *>> parse_function_parameters(bool allow_self);

  Match<ast::Type *> parse_function_return_type();

  Match<ast::FunctionDeclaration *> parse_function_declaration(ast::Identifier *name, prefix prefixes, bool require_body = true, bool allow_self = false);

  Match<ast::Declaration *> parse_capability_member(prefix prefixes);

  Match<ast::CapabilityDeclaration *> parse_capability_declaration(ast::Identifier *name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes);

  Match<ast::StructDeclaration *> parse_struct_declaration(ast::Identifier *name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes);

  Match<ast::TypeDeclaration *> parse_type_declaration(ast::Identifier *name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes);

  Match<ast::Declaration *> named(prefix prefixes);

  Match<ast::FieldDeclaration *> parse_field_declaration();

  // statements
  Match<ast::Statement *> parse_statement();
  Match<ast::ReturnStatement *> parse_return_statement();
  Match<ast::ExpressionStatement *> parse_expression_statement();
  Match<ast::BreakStatement *> parse_break_statement();
  Match<ast::ContinueStatement *> parse_continue_statement();

  // patterns
  Match<ast::PatternNode *> parse_pattern();
  Match<ast::EnumVariantPattern *> parse_enum_variant_pattern(ast::Identifier *first);
  Match<ast::NamedPattern *> parse_named_pattern(ast::Identifier *name);

  // expressions

private:
  ast::Expression *parse_assignment(ast::Expression *);
  std::optional<std::vector<ast::Type *>> parse_type_arguments();
  ast::Expression *parse_generic_application(ast::Expression *expression);

  Match<std::vector<ast::BlockItem *>> parse_block_items();

  ExpressionResult parse_expression();
  ExpressionResult parse_primary_expression();
  ExpressionResult parse_postfix_expression();

  ExpressionResult parse_unary_expression();
  ast::Expression *parse_binary_expression(int, ast::Expression *);

  Parser::MatchArmResult parse_match_arm();
  ExpressionResult parse_match_expression();

  ExpressionResult parse_number_literal();
  ExpressionResult parse_array_literal();
  ExpressionResult parse_null_literal();
  ExpressionResult parse_string_literal();
  ExpressionResult parse_bool_literal();
  ExpressionResult parse_struct_literal(ast::Type *type);
  ExpressionResult parse_object_literal(ast::Type *type);
  ExpressionResult parse_if_expression();
  ExpressionResult parse_while_expression();
  ExpressionResult parse_block_expression();
  ExpressionResult parse_grouped_expression();
  ExpressionResult parse_identifier_expression();

  ast::Expression *parse_member_access(ast::Expression *expr);
  ast::Expression *parse_index_access(ast::Expression *expr);
  ast::CallExpressionNode *parse_call(ast::Expression *expr);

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
