#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/declaration/CapabilityDeclaration.hpp"
#include "celestia/frontend/ast/declaration/Declaration.hpp"
#include "celestia/frontend/ast/declaration/EnumDeclaration.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ImplementationDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ImportDeclaration.hpp"
#include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
#include "celestia/frontend/ast/declaration/TypeDeclaration.hpp"
#include "celestia/frontend/ast/declaration/VariableDeclaration.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/semantic/resolver/Trace.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"

namespace celestia::syntax {

Match<ast::Declaration *> Parser::parse_declaration() {

  auto prefixies = parse_prefixes();

  auto &tokens = context.tokens();

  switch (tokens.kind()) {

  case TokenKind::MODULE_KEYWORD: return upcast<ast::Declaration>(parse_module_declaration());
  case TokenKind::IMPORT_KEYWORD: return upcast<ast::Declaration>(parse_import_declaration());

  // Local and module-level variables use the direct form:
  // let value = expression
  // mut value = expression
  // const value = expression
  case TokenKind::LET_KEYWORD:
  case TokenKind::MUT_KEYWORD:
  case TokenKind::CONST_KEYWORD:
    return upcast<ast::Declaration>(parse_variable_declaration(prefixies));

  default: break;
  }

  // Only treat an identifier (optionally followed by generic parameters) as a
  // declaration name when the complete name is followed by ':'.
  if (tokens.kind(1) != TokenKind::COLON) {
    if (tokens.kind(1) != TokenKind::LESS) return Match<ast::Declaration *>::no_match();

    int depth = 0;
    bool followed_by_colon = false;

    for (size_t i = 1; i < 256; ++i) {
      const auto kind = tokens.kind(i);

      if (kind == TokenKind::LESS) {
        ++depth;
      } else if (kind == TokenKind::GREATER) {
        if (depth == 0) break;
        --depth;
        if (depth == 0) {
          followed_by_colon = tokens.kind(i + 1) == TokenKind::COLON;
          break;
        }
      } else if (depth == 0) {
        break;
      }
    }

    if (!followed_by_colon) return Match<ast::Declaration *>::no_match();
  }

  auto name_result = parse_declaration_name();

  if (name_result.is_error()) { return Match<ast::Declaration *>::fail(); }

  if (name_result.is_no_match()) { return Match<ast::Declaration *>::no_match(); }

  auto *declaration_name = name_result.value();
  auto *name = declaration_name->name;
  auto generic_parameters = std::move(declaration_name->parameters);

  tokens.skip_trivia();

  if (!tokens.match(TokenKind::COLON)) {

    parser::diagnostics::report_expected(context, TokenKind::COLON);

    synchronize_declaration();

    return Match<ast::Declaration *>::fail();
  }

  tokens.skip_trivia();

  switch (tokens.kind()) {

  case TokenKind::LET_KEYWORD:
  case TokenKind::MUT_KEYWORD:
  case TokenKind::CONST_KEYWORD:
    if (!generic_parameters.empty()) {
      parser::diagnostics::report_expected(context, TokenKind::COLON);
      return Match<ast::Declaration *>::fail();
    }
    return upcast<ast::Declaration>(parse_variable_declaration(prefixies));
  case TokenKind::FUN_KEYWORD: return upcast<ast::Declaration>(parse_function_declaration(name, std::move(generic_parameters), prefixies));
  case TokenKind::CAP_KEYWORD: return upcast<ast::Declaration>(parse_capability_declaration(name, std::move(generic_parameters), prefixies));
  case TokenKind::STRUCT_KEYWORD: return upcast<ast::Declaration>(parse_struct_declaration(name, std::move(generic_parameters), prefixies));
  case TokenKind::TYPE_KEYWORD: return upcast<ast::Declaration>(parse_type_declaration(name, std::move(generic_parameters), prefixies));
  case TokenKind::ENUM_KEYWORD: return upcast<ast::Declaration>(parse_enum_declaration(name, std::move(generic_parameters), prefixies));
  case TokenKind::IMPL_KEYWORD:
    if (!generic_parameters.empty()) {
      parser::diagnostics::report_expected(context, TokenKind::COLON);
      return Match<ast::Declaration *>::fail();
    }
    return upcast<ast::Declaration>(parse_impl_declaration(name, prefixies));

  default: synchronize_declaration(); return Match<ast::Declaration *>::fail();
  }
}

prefix Parser::parse_prefixes() {

  prefix prefixes;

  auto &tokens = context.tokens();

  while (Token *tok = tokens.current()) {
    ast::PrefixKind kind;

    switch (tok->kind()) {
    case TokenKind::STATIC: kind = ast::PrefixKind::Static; break;

    case TokenKind::EXTERN: kind = ast::PrefixKind::Extern; break;

    case TokenKind::EXPORT_KEYWORD: kind = ast::PrefixKind::Export; break;

    default: return prefixes;
    }

    tokens.consume();

    prefixes.push_back(context.arena().alloc<ast::DeclarationPrefix>(kind));
  }

  return prefixes;
}
// Enum variant
Match<ast::EnumVariant *> Parser::parse_enum_variant() {

  auto &tokens = context.tokens();

  tokens.skip_trivia();

  auto name_result = parse_identifier_name();

  if (name_result.is_error()) { return Match<ast::EnumVariant *>::fail(); }

  if (name_result.is_no_match()) { return Match<ast::EnumVariant *>::no_match(); }

  auto *name = name_result.value();

  tokens.skip_trivia();

  std::vector<ast::Type *> arguments;

  if (tokens.check(TokenKind::OPEN_PAREN)) {

    auto arguments_result = parse_delimited_list<ast::Type *>(context, TokenKind::OPEN_PAREN, TokenKind::CLOSE_PAREN, TokenKind::COMMA, [&]() { return parse_type(); });

    if (arguments_result.is_error()) { return Match<ast::EnumVariant *>::fail(); }

    if (arguments_result.is_no_match()) { return Match<ast::EnumVariant *>::fail(); }

    arguments = std::move(arguments_result.value());
  }

  return Match<ast::EnumVariant *>::ok(context.get_ast().alloc<ast::EnumVariant>(name, std::move(arguments)));
}
// Enum declaration
Match<ast::EnumDeclaration *> Parser::parse_enum_declaration(identifier_ptr name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes) {

  auto &tokens = context.tokens();

  // enum
  if (!tokens.match(TokenKind::ENUM_KEYWORD)) { return Match<ast::EnumDeclaration *>::no_match(); }

  tokens.skip_trivia();

  auto variants_result = parse_delimited_items<ast::EnumVariant *>(context, TokenKind::OPEN_BRACE, TokenKind::CLOSE_BRACE, [&]() { return parse_enum_variant(); });

  if (variants_result.is_error()) { return Match<ast::EnumDeclaration *>::fail(); }

  if (variants_result.is_no_match()) {

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);

    return Match<ast::EnumDeclaration *>::fail();
  }

  return Match<ast::EnumDeclaration *>::ok(context.get_ast().alloc<ast::EnumDeclaration>(name, std::move(generic_parameters), std::move(variants_result.value())));
}

// Field declaration
Match<ast::FieldDeclaration *> Parser::parse_field_declaration() {

  auto &tokens = context.tokens();

  tokens.skip_trivia();

  auto name_result = parse_identifier_name();

  if (name_result.is_error()) { return Match<ast::FieldDeclaration *>::fail(); }

  if (name_result.is_no_match()) { return Match<ast::FieldDeclaration *>::no_match(); }

  auto *identifier = name_result.value();

  if (!tokens.match(TokenKind::COLON)) {

    parser::diagnostics::report_expected(context, TokenKind::COLON);

    return Match<ast::FieldDeclaration *>::fail();
  }

  auto type_result = parse_type();

  if (type_result.is_error()) { return Match<ast::FieldDeclaration *>::fail(); }

  if (type_result.is_no_match()) {

    parser::diagnostics::report_expected_type(context);

    return Match<ast::FieldDeclaration *>::fail();
  }

  return Match<ast::FieldDeclaration *>::ok(context.get_ast().alloc<ast::FieldDeclaration>(identifier, type_result.value()));
}

// Variable declaration
Match<ast::VariableDeclaration *> Parser::parse_variable_declaration(prefix prefixes) {

  auto &tokens = context.tokens();

  switch (tokens.kind()) {

  case TokenKind::LET_KEYWORD:
  case TokenKind::MUT_KEYWORD:
  case TokenKind::CONST_KEYWORD: tokens.consume(); break;

  default: return Match<ast::VariableDeclaration *>::no_match();
  }

  auto pattern_result = parse_pattern();

  if (pattern_result.is_error() || pattern_result.is_no_match()) { return Match<ast::VariableDeclaration *>::fail(); }

  ast::Expression *initializer = nullptr;

  if (tokens.match(TokenKind::ASSIGN)) {

    auto initializer_result = parse_expression();

    if (!initializer_result) {

      parser::diagnostics::report_expected_expression(context);

      return Match<ast::VariableDeclaration *>::fail();
    }

    initializer = initializer_result;
  }

  auto *node = context.get_ast().alloc<ast::VariableDeclaration>(pattern_result.value(), initializer);

  node->slice = pattern_result.value()->slice;

  if (initializer) node->slice.extend_to(initializer->slice);

  return Match<ast::VariableDeclaration *>::ok(node);
}

// Capability member
Match<ast::Declaration *> Parser::parse_capability_member(prefix prefixes) {

  auto &tokens = context.tokens();

  /*
   * Named members use:
   *
   * foo: fun(...)
   * T: type
   */

  auto name_result = parse_declaration_name();

  if (name_result.is_error()) { return Match<ast::Declaration *>::fail(); }

  if (name_result.is_no_match()) { return Match<ast::Declaration *>::no_match(); }

  auto *declaration_name = name_result.value();
  auto *name = declaration_name->name;
  auto generic_parameters = std::move(declaration_name->parameters);

  tokens.skip_trivia();

  if (!tokens.match(TokenKind::COLON)) {

    parser::diagnostics::report_expected(context, TokenKind::COLON);

    return Match<ast::Declaration *>::fail();
  }

  tokens.skip_trivia();

  switch (tokens.kind()) {

  case TokenKind::TYPE_KEYWORD: {

    auto result = parse_type_declaration(name, std::move(generic_parameters), prefixes);

    if (result.is_error()) { return Match<ast::Declaration *>::fail(); }

    return Match<ast::Declaration *>::ok(result.value());
  }

  case TokenKind::FUN_KEYWORD: {

    auto result = parse_function_declaration(name, std::move(generic_parameters), prefixes, false);

    if (result.is_error()) { return Match<ast::Declaration *>::fail(); }

    return Match<ast::Declaration *>::ok(result.value());
  }

  default: return Match<ast::Declaration *>::no_match();
  }
}

// Implementation declaration
Match<ast::ImplDeclaration *> Parser::parse_impl_declaration(identifier_ptr name, prefix prefixes) {

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::IMPL_KEYWORD)) { return Match<ast::ImplDeclaration *>::no_match(); }

  tokens.skip_trivia();

  // impl Iterable<Int>
  auto capability_result = parse_type();

  if (capability_result.is_error() || capability_result.is_no_match()) {

    parser::diagnostics::report_expected_type(context);

    return Match<ast::ImplDeclaration *>::fail();
  }

  auto *capability = capability_result.value();

  tokens.skip_trivia();

  // for
  if (!tokens.match(TokenKind::FOR_KEYWORD)) {

    parser::diagnostics::report_expected(context, TokenKind::FOR_KEYWORD);

    return Match<ast::ImplDeclaration *>::fail();
  }

  tokens.skip_trivia();

  // Array<Int>
  auto target_result = parse_type();

  if (target_result.is_error() || target_result.is_no_match()) {

    parser::diagnostics::report_expected_type(context);

    return Match<ast::ImplDeclaration *>::fail();
  }

  auto *target = target_result.value();

  tokens.skip_trivia();

  // {
  if (!tokens.match(TokenKind::OPEN_BRACE)) {

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);

    return Match<ast::ImplDeclaration *>::fail();
  }

  std::vector<ast::FunctionDeclaration *> members;

  tokens.skip_trivia();

  bool closed = false;

  while (!tokens.is_end()) {

    tokens.skip_trivia();

    if (tokens.match(TokenKind::CLOSE_BRACE)) {

      closed = true;
      break;
    }

    /*
     * impl members:
     *
     * add: fun(a: Int) -> Int { ... }
     */

    auto name_result = parse_declaration_name();

    if (name_result.is_error()) { return Match<ast::ImplDeclaration *>::fail(); }

    if (name_result.is_no_match()) {

      parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);

      return Match<ast::ImplDeclaration *>::fail();
    }

    auto *declaration_name = name_result.value();
    auto *name = declaration_name->name;
    auto generic_parameters = std::move(declaration_name->parameters);

    tokens.skip_trivia();

    if (!tokens.match(TokenKind::COLON)) {

      parser::diagnostics::report_expected(context, TokenKind::COLON);

      return Match<ast::ImplDeclaration *>::fail();
    }

    tokens.skip_trivia();

    auto function_result = parse_function_declaration(name, std::move(generic_parameters), {}, true);

    if (function_result.is_error()) { return Match<ast::ImplDeclaration *>::fail(); }

    if (function_result.is_no_match()) {

      parser::diagnostics::report_expected(context, TokenKind::FUN_KEYWORD);

      return Match<ast::ImplDeclaration *>::fail();
    }

    members.push_back(function_result.value());

    tokens.skip_trivia();
  }

  if (!closed) {

    parser::diagnostics::report_expected(context, TokenKind::CLOSE_BRACE);

    return Match<ast::ImplDeclaration *>::fail();
  }

  return Match<ast::ImplDeclaration *>::ok(context.get_ast().alloc<ast::ImplDeclaration>(target, capability, std::move(members)));
}

// Capability declaration
Match<ast::CapabilityDeclaration *> Parser::parse_capability_declaration(identifier_ptr name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes) {

  auto &tokens = context.tokens();

  // cap
  if (!tokens.match(TokenKind::CAP_KEYWORD)) { return Match<ast::CapabilityDeclaration *>::no_match(); }

  tokens.skip_trivia();

  // {
  if (!tokens.match(TokenKind::OPEN_BRACE)) {

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);

    return Match<ast::CapabilityDeclaration *>::fail();
  }

  debug::Trace::log(debug::Category::Parser, "capability body started");

  std::vector<ast::Declaration *> members;

  tokens.skip_trivia();

  bool closed = false;

  while (!tokens.is_end()) {

    tokens.skip_trivia();

    if (tokens.match(TokenKind::CLOSE_BRACE)) {

      closed = true;

      debug::Trace::log(debug::Category::Parser, "capability body ended");

      break;
    }

    auto member_result = parse_capability_member(prefixes);

    if (member_result.is_error()) { return Match<ast::CapabilityDeclaration *>::fail(); }

    if (member_result.is_no_match()) {

      parser::diagnostics::report_expected(context, TokenKind::FUN_KEYWORD);

      return Match<ast::CapabilityDeclaration *>::fail();
    }

    members.push_back(member_result.value());
  }

  if (!closed) {

    parser::diagnostics::report_expected(context, TokenKind::CLOSE_BRACE);

    return Match<ast::CapabilityDeclaration *>::fail();
  }

  debug::Trace::log(debug::Category::Parser, "creating CapabilityDeclaration with {} members", members.size());

  return Match<ast::CapabilityDeclaration *>::ok(context.get_ast().alloc<ast::CapabilityDeclaration>(name, std::move(generic_parameters), std::move(members)));
}

// Type declaration
Match<ast::TypeDeclaration *> Parser::parse_type_declaration(identifier_ptr name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes) {

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::TYPE_KEYWORD)) { return Match<ast::TypeDeclaration *>::no_match(); }

  return Match<ast::TypeDeclaration *>::ok(context.get_ast().alloc<ast::TypeDeclaration>(name, std::move(generic_parameters)));
}

// Struct declaration
Match<ast::StructDeclaration *> Parser::parse_struct_declaration(identifier_ptr name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes) {

  auto &tokens = context.tokens();

  // struct
  if (!tokens.match(TokenKind::STRUCT_KEYWORD)) { return Match<ast::StructDeclaration *>::no_match(); }

  tokens.skip_trivia();

  std::vector<ast::Type *> compositions;

  // struct(Type, Type, ...)
  if (tokens.match(TokenKind::OPEN_PAREN)) {

    tokens.skip_trivia();

    // Empty composition list: struct()
    if (!tokens.match(TokenKind::CLOSE_PAREN)) {

      while (true) {

        auto type_result = parse_type();

        if (type_result.is_error()) { return Match<ast::StructDeclaration *>::fail(); }

        if (type_result.is_no_match()) {

          parser::diagnostics::report_expected_type(context);

          return Match<ast::StructDeclaration *>::fail();
        }

        compositions.push_back(type_result.value());

        tokens.skip_trivia();

        if (!tokens.match(TokenKind::COMMA)) { break; }

        tokens.skip_trivia();
      }

      if (!tokens.match(TokenKind::CLOSE_PAREN)) {

        parser::diagnostics::report_expected(context, TokenKind::CLOSE_PAREN);

        return Match<ast::StructDeclaration *>::fail();
      }
    }
  }

  tokens.skip_trivia();

  // {
  if (!tokens.match(TokenKind::OPEN_BRACE)) {

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);

    return Match<ast::StructDeclaration *>::fail();
  }

  std::vector<ast::FieldDeclaration *> fields;

  bool closed = false;

  while (!tokens.is_end()) {

    tokens.skip_trivia();

    if (tokens.match(TokenKind::CLOSE_BRACE)) {

      closed = true;
      break;
    }

    auto field_result = parse_field_declaration();

    if (field_result.is_error()) { return Match<ast::StructDeclaration *>::fail(); }

    if (field_result.is_no_match()) {

      parser::diagnostics::report_expected(context, diagnostic::ExpectedKind::Identifier);

      return Match<ast::StructDeclaration *>::fail();
    }

    fields.push_back(field_result.value());

    tokens.skip_trivia();
    tokens.match(TokenKind::COMMA);
  }

  if (!closed) {

    parser::diagnostics::report_expected(context, TokenKind::CLOSE_BRACE);

    return Match<ast::StructDeclaration *>::fail();
  }

  return Match<ast::StructDeclaration *>::ok(context.get_ast().alloc<ast::StructDeclaration>(name, std::move(generic_parameters), std::move(compositions), std::move(fields)));
}

// Function declaration
Match<ast::FunctionDeclaration *> Parser::parse_function_declaration(identifier_ptr name, std::vector<ast::GenericParameter *> generic_parameters, prefix prefixes, bool require_body) {

  auto &tokens = context.tokens();

  // fun
  if (!tokens.match(TokenKind::FUN_KEYWORD)) { return Match<ast::FunctionDeclaration *>::no_match(); }

  tokens.skip_trivia();

  // Parameters
  if (!tokens.check(TokenKind::OPEN_PAREN)) {

    parser::diagnostics::report_expected(context, TokenKind::OPEN_PAREN);

    synchronize_declaration();

    return Match<ast::FunctionDeclaration *>::fail();
  }

  auto parameters = parse_delimited_list<ast::PatternNode *>(context, TokenKind::OPEN_PAREN, TokenKind::CLOSE_PAREN, TokenKind::COMMA, [&]() -> Match<ast::PatternNode *> {
    auto result = parse_pattern();

    if (result.is_error()) { return Match<ast::PatternNode *>::fail(); }

    if (result.is_no_match()) {

      parser::diagnostics::report_expected_pattern(context);

      return Match<ast::PatternNode *>::fail();
    }

    return result;
  });

  if (parameters.is_error()) {

    synchronize_declaration();

    return Match<ast::FunctionDeclaration *>::fail();
  }

  // -> Type
  ast::Type *return_type = nullptr;

  if (tokens.match(TokenKind::ARROW)) {

    auto result = parse_type();

    if (result.is_error()) {

      synchronize_declaration();

      return Match<ast::FunctionDeclaration *>::fail();
    }

    if (result.is_no_match()) {

      parser::diagnostics::report_expected_type(context);

      synchronize_declaration();

      return Match<ast::FunctionDeclaration *>::fail();
    }

    return_type = result.value();

  } else {

    auto result = speculate([&] { return parse_type(); });

    if (result.is_error()) { return Match<ast::FunctionDeclaration *>::fail(); }

    if (result.is_ok()) {

      parser::diagnostics::report_missing_return_arrow(context);

      synchronize_declaration();

      return Match<ast::FunctionDeclaration *>::fail();
    }
  }

  // { ... }
  ast::BlockExpression *body = nullptr;

  if (tokens.check(TokenKind::OPEN_BRACE)) {

    auto body_result = parse_block_expression();

    if (!body_result) {

      parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);

      return Match<ast::FunctionDeclaration *>::fail();
    }

    body = body_result;

  } else if (require_body) {

    parser::diagnostics::report_expected(context, TokenKind::OPEN_BRACE);

    synchronize_declaration();

    return Match<ast::FunctionDeclaration *>::fail();
  }

  debug::Trace::log(debug::Category::Parser, "creating FunctionDeclaration");

  return Match<ast::FunctionDeclaration *>::ok(context.get_ast().alloc<ast::FunctionDeclaration>(name, std::move(generic_parameters), std::move(parameters.value()), return_type, body));
}

} // namespace celestia::syntax