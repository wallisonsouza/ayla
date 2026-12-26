#include "celestia/core/token/TokenKind.hpp"
#include "celestia/frontend/ast/NodeKind.hpp"
#include "celestia/frontend/ast/expression/AssignmentExpression.hpp"
#include "celestia/frontend/ast/expression/BinaryExpression.hpp"
#include "celestia/frontend/ast/expression/CallExpression.hpp"
#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/expression/GenericApplicationExpression.hpp"
#include "celestia/frontend/ast/expression/IdentifierExpression.hpp"
#include "celestia/frontend/ast/expression/IndexAcessExpression.hpp"
#include "celestia/frontend/ast/expression/MemberAccessExpression.hpp"
#include "celestia/frontend/ast/expression/NullLiteral.hpp"
#include "celestia/frontend/ast/expression/UnaryExpression.hpp"

#include "celestia/frontend/ast/expression/BlockExpression.hpp"
#include "celestia/frontend/ast/expression/IfExpression.hpp"
#include "celestia/frontend/ast/expression/MatchExpression.hpp"
#include "celestia/frontend/ast/expression/WhileExpression.hpp"

#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"

#include "celestia/frontend/syntax/parser/Panic.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
#include "debug/Trace.hpp"

namespace celestia::syntax {

Parser::ExpressionResult Parser::parse_match_expression() {
  auto &tokens = context.tokens();

  auto *start = tokens.current();

  if (!tokens.match(TokenKind::MATCH)) { return ExpressionResult::no_match(); }

  tokens.skip_trivia();

  auto value_result = parse_expression();

  if (!value_result.is_ok()) { return ExpressionResult::fail(); }

  auto *value = value_result.value();

  tokens.skip_trivia();

  if (!tokens.match(TokenKind::OPEN_BRACE)) { return ExpressionResult::fail(); }

  tokens.skip_trivia();

  std::vector<ast::MatchArm *> arms;

  while (!tokens.is_end()) {
    if (tokens.check(TokenKind::CLOSE_BRACE)) break;

    auto pattern_result = parse_pattern();

    if (!pattern_result.is_ok()) { return ExpressionResult::fail(); }

    auto *pattern = pattern_result.value();

    tokens.skip_trivia();

    if (!tokens.match(TokenKind::ARROW)) { return ExpressionResult::fail(); }

    tokens.skip_trivia();

    auto body_result = parse_expression();

    if (!body_result.is_ok()) { return ExpressionResult::fail(); }

    arms.push_back(context.get_ast().alloc<ast::MatchArm>(pattern, body_result.value()));

    tokens.skip_trivia();
  }

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_BRACE)) { return ExpressionResult::fail(); }

  auto *node = context.get_ast().alloc<ast::MatchExpression>(value, std::move(arms));

  node->slice = start->slice;
  node->slice.extend_to(close->slice);

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_while_expression() {
  auto &tokens = context.tokens();

  auto *start = tokens.current();

  if (!tokens.match(TokenKind::WHILE_KEYWORD)) { return ExpressionResult::no_match(); }

  tokens.skip_trivia();

  auto condition_result = parse_expression();

  if (!condition_result.is_ok()) {
    // report error
    return ExpressionResult::fail();
  }

  auto *condition = condition_result.value();

  if (condition->kind == ast::NodeKind::Assignment) {
    // report error
    return ExpressionResult::fail();
  }

  tokens.skip_trivia();

  auto block_result = parse_block_expression();

  if (!block_result.is_ok()) {
    // report error
    return ExpressionResult::fail();
  }

  auto *block = block_result.value();

  auto *node = context.get_ast().alloc<ast::WhileExpression>(condition, block);

  node->slice = start->slice;
  node->slice.extend_to(block->slice);

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_if_expression() {
  auto &tokens = context.tokens();

  auto *start = tokens.current();

  if (!tokens.match(TokenKind::IF_KEYWORD)) { return ExpressionResult::no_match(); }

  tokens.skip_trivia();

  auto condition_result = parse_expression();

  if (!condition_result.is_ok()) {
    parser::diagnostics::report_expected_expression(context);
    return ExpressionResult::fail();
  }

  auto *condition = condition_result.value();

  if (condition->kind == ast::NodeKind::Assignment) {
    // report error
    return ExpressionResult::fail();
  }

  tokens.skip_trivia();

  auto then_result = parse_block_expression();

  if (!then_result.is_ok()) { return ExpressionResult::fail(); }

  auto *then_block = then_result.value();

  tokens.skip_trivia();

  ast::Expression *else_block = nullptr;

  if (tokens.match(TokenKind::ELSE_KEYWORD)) {
    tokens.skip_trivia();

    auto else_result = tokens.check(TokenKind::IF_KEYWORD) ? parse_if_expression() : parse_block_expression();

    if (!else_result.is_ok()) { return ExpressionResult::fail(); }

    else_block = else_result.value();
  }

  auto *node = context.get_ast().alloc<ast::IfExpression>(condition, then_block, else_block);

  node->keyword_slice = start->slice;
  node->slice = start->slice;

  if (else_block)
    node->slice.extend_to(else_block->slice);
  else
    node->slice.extend_to(then_block->slice);

  return ExpressionResult::ok(node);
}

Parser::ExpressionResult Parser::parse_block_expression() {
  auto &tokens = context.tokens();

  auto *open = tokens.current();

  if (!tokens.match(TokenKind::OPEN_BRACE)) { return Parser::ExpressionResult::no_match(); }

  auto start = open->slice;

  tokens.skip_trivia();

  auto result = parse_block_items();

  if (!result.is_ok()) { return Parser::ExpressionResult::fail(); }

  auto parsed = std::move(result.value());

  ast::Expression *value = nullptr;
  std::vector<ast::BlockItem *> items;

  // `_` means that the block has no value.
  const bool has_no_value = tokens.match(TokenKind::UNDERSCORE);

  if (!has_no_value && !parsed.empty()) {
    if (auto *expr = dynamic_cast<ast::Expression *>(parsed.back())) {
      value = expr;
      parsed.pop_back();
    }
  }

  tokens.skip_trivia();

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_BRACE)) { return Parser::ExpressionResult::fail(); }

  for (auto *node : parsed) {
    if (auto *expr = dynamic_cast<ast::Expression *>(node)) {
      items.push_back(context.get_ast().alloc<ast::ExpressionStatement>(expr));
      continue;
    }

    items.push_back(static_cast<ast::BlockItem *>(node));
  }

  auto *block = context.get_ast().alloc<ast::BlockExpression>(std::move(items), value);

  block->slice = start;
  block->slice.extend_to(close->slice);

  return Parser::ExpressionResult::ok(block);
}

Match<std::vector<ast::BlockItem *>> Parser::parse_block_items() {
  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[BlockItems] begin token={}", token_kind_name(tokens.kind()));

  std::vector<ast::BlockItem *> items;

  while (!tokens.is_end()) {
    tokens.skip_trivia();

    if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::UNDERSCORE)) break;

    const auto item_start = tokens.position();

    debug::Trace::log(debug::Category::Parser, "[BlockItems] item begin token={}", token_kind_name(tokens.kind()));

    ast::BlockItem *item = nullptr;
    auto declaration = parse_declaration();

    debug::Trace::log(debug::Category::Parser, "[BlockItems] declaration status={} token={}", declaration.is_ok() ? "ok" : (declaration.is_error() ? "error" : "no-match"),
                      token_kind_name(tokens.kind()));

    if (declaration.is_ok()) {
      item = declaration.value();
    } else if (declaration.is_error()) {
      debug::Trace::log(debug::Category::Parser, "[BlockItems] declaration failed; recovering token={}", token_kind_name(tokens.kind()));

      // Do not let a broken declaration consume the rest of the block.
      // Also guarantee progress if the declaration parser failed without
      // consuming anything.
      if (tokens.position() == item_start && !tokens.check(TokenKind::CLOSE_BRACE) && !tokens.check(TokenKind::UNDERSCORE) && !tokens.is_end()) { tokens.consume(); }

      Panic::synchronize_block_item(context);
      continue;
    } else {
      auto statement = parse_statement();

      if (statement.is_ok()) {
        item = statement.value();
      } else if (statement.is_error()) {
        debug::Trace::log(debug::Category::Parser, "[BlockItems] statement failed token={}", token_kind_name(tokens.kind()));

        Panic::synchronize_block_item(context);
        continue;
      } else {
        auto expression = parse_expression();

        if (expression.is_ok()) {
          item = expression.value();
        } else {
          debug::Trace::log(debug::Category::Parser, "[BlockItems] expression {} token={}", expression.is_error() ? "failed" : "not recognized", token_kind_name(tokens.kind()));

          if (expression.is_no_match()) parser::diagnostics::report_unexpected(context);

          if (tokens.position() == item_start && !tokens.check(TokenKind::CLOSE_BRACE) && !tokens.check(TokenKind::UNDERSCORE) && !tokens.is_end()) { tokens.consume(); }

          Panic::synchronize_block_item(context);
          continue;
        }
      }
    }

    items.push_back(item);

    // A block item is separated by a newline. The closing brace and '_'
    // terminate the item list without requiring a separator.
    if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::UNDERSCORE)) break;

    if (!tokens.match(TokenKind::NEW_LINE)) {
      debug::Trace::log(debug::Category::Parser, "[BlockItems] expected newline, found={}", token_kind_name(tokens.kind()));

      parser::diagnostics::report_expected(context, TokenKind::NEW_LINE);
      Panic::synchronize_block_item(context);
      continue;
    }

    tokens.skip_trivia();
  }

  return Match<std::vector<ast::BlockItem *>>::ok(std::move(items));
}

Match<ast::Expression *> Parser::parse_expression() {
  auto &tokens = context.tokens();

  debug::Trace::log(debug::Category::Parser, "[Expression] enter token={}", token_kind_name(tokens.kind()));

  auto lhs_result = parse_unary_expression();

  if (!lhs_result.is_ok()) { return lhs_result; }

  auto *lhs = lhs_result.value();

  auto *result = parse_binary_expression(0, lhs);

  debug::Trace::log(debug::Category::Parser, "[Expression] exit success={} next={}", result != nullptr, token_kind_name(tokens.kind()));

  if (!result) { return Match<ast::Expression *>::fail(); }

  return Match<ast::Expression *>::ok(result);
}

// ------------------------------------------------------------
// grouped expression
// ------------------------------------------------------------

Parser::ExpressionResult Parser::parse_grouped_expression() {
  auto &tokens = context.tokens();

  auto *open = tokens.current();

  if (!tokens.match(TokenKind::OPEN_PAREN)) { return ExpressionResult::no_match(); }

  auto expr_result = parse_expression();

  if (!expr_result.is_ok()) { return ExpressionResult::fail(); }

  auto *expr = expr_result.value();

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_PAREN)) { return ExpressionResult::fail(); }

  /*
   * A expressão continua sendo a mesma expressão
   * semanticamente, mas seu slice representa o
   * agrupamento completo.
   *
   * (a + b)
   * ^^^^^^^
   */
  expr->slice = open->slice;
  expr->slice.extend_to(close->slice);

  return ExpressionResult::ok(expr);
}
Parser::ExpressionResult Parser::parse_primary_expression() {
  auto *token = context.tokens().current();

  if (!token) { return ExpressionResult::no_match(); }

  switch (token->desc->kind) {
  case TokenKind::NUMBER_LITERAL: return parse_number_literal();

  case TokenKind::STRING_LITERAL: return parse_string_literal();

  case TokenKind::TRUE:
  case TokenKind::FALSE: return parse_bool_literal();

  case TokenKind::NULL_LITERAL: return parse_null_literal();

  case TokenKind::IDENTIFIER: return parse_identifier_expression();

  case TokenKind::OPEN_PAREN: return parse_grouped_expression();

  case TokenKind::OPEN_BRACKET: return parse_array_literal();

  case TokenKind::OPEN_BRACE: return parse_block_expression();

  case TokenKind::IF_KEYWORD: return parse_if_expression();

  case TokenKind::WHILE_KEYWORD: return parse_while_expression();

  case TokenKind::MATCH: return parse_match_expression();

  default: return ExpressionResult::no_match();
  }
}

// ------------------------------------------------------------
// assignment
// ------------------------------------------------------------

ast::Expression *Parser::parse_assignment(ast::Expression *target) {

  assert(target);

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::ASSIGN)) return nullptr;

  auto value_result = parse_expression();

  if (!value_result.is_ok()) return nullptr;

  auto *value = value_result.value();

  auto *node = context.get_ast().alloc<ast::AssignmentExpressionNode>(target, value);

  node->slice = target->slice;
  node->slice.extend_to(value->slice);

  return node;
}

// ------------------------------------------------------------
// binary
// ------------------------------------------------------------

ast::Expression *Parser::parse_binary_expression(int min_bp, ast::Expression *left) {

  assert(left);

  while (true) {

    auto *token = context.tokens().current();

    if (!token) break;

    auto *info = context.operators().get(token->desc->kind);

    if (!info || info->kind != core::OperatorKind::Infix) break;

    if (info->lbp < min_bp) break;

    if (!std::holds_alternative<BinaryOperation>(info->op)) return nullptr;

    context.tokens().consume();

    auto *right = parse_unary_expression().value();

    if (!right) return nullptr;

    right = parse_binary_expression(info->rbp, right);

    if (!right) return nullptr;

    auto op = std::get<BinaryOperation>(info->op);

    auto *binary = context.get_ast().alloc<ast::BinaryExpression>(left, op, right);

    /*
     * Não alteramos o slice de `left`.
     *
     * Cada BinaryExpression possui seu próprio
     * intervalo.
     *
     * a + b
     * ^^^^^
     *
     * a + b * c
     * ^^^^^^^^^
     */
    binary->slice = left->slice;
    binary->slice.extend_to(right->slice);

    left = binary;
  }

  return left;
}

// ------------------------------------------------------------
// postfix
// ------------------------------------------------------------

Parser::ExpressionResult Parser::parse_postfix_expression() {
  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[Postfix] begin token={}", token_kind_name(tokens.kind()));

  auto primary_result = parse_primary_expression();

  if (!primary_result.is_ok()) {
    debug::Trace::log(debug::Category::Parser, "[Postfix] primary failed token={}", token_kind_name(tokens.kind()));

    return primary_result;
  }

  auto *expr = primary_result.value();

  debug::Trace::log(debug::Category::Parser, "[Postfix] primary parsed kind={} next={}", static_cast<uint32_t>(expr->kind), token_kind_name(tokens.kind()));

  while (true) {
    auto *token = tokens.current();

    if (!token) {
      debug::Trace::log(debug::Category::Parser, "[Postfix] no current token");
      break;
    }

    const auto token_kind = token->desc->kind;

    debug::Trace::log(debug::Category::Parser, "[Postfix] loop token={}", static_cast<uint32_t>(token_kind));

    if (token_kind == TokenKind::LESS) {
      debug::Trace::log(debug::Category::Parser, "[Postfix] LESS detected, trying generic application");

      tokens.add_checkpoint();

      auto *generic = parse_generic_application(expr);

      if (generic) {
        auto *next = tokens.current();
        const auto next_kind = next ? next->desc->kind : TokenKind::EndOfFile;
        auto *operator_info = next ? context.operators().get(next_kind) : nullptr;

        const bool valid_follow = next_kind == TokenKind::OPEN_PAREN || next_kind == TokenKind::DOT || next_kind == TokenKind::OPEN_BRACKET || next_kind == TokenKind::COMMA ||
                                  next_kind == TokenKind::CLOSE_PAREN || next_kind == TokenKind::CLOSE_BRACKET || next_kind == TokenKind::CLOSE_BRACE || next_kind == TokenKind::NEW_LINE ||
                                  next_kind == TokenKind::EndOfFile || (operator_info && operator_info->kind == core::OperatorKind::Infix);

        debug::Trace::log(debug::Category::Parser, "[Postfix] generic parsed next={} valid_follow={}", static_cast<uint32_t>(next_kind), valid_follow);

        if (valid_follow) {
          tokens.discard_checkpoint();
          expr = generic;

          debug::Trace::log(debug::Category::Parser, "[Postfix] generic application accepted, expr kind={}", static_cast<uint32_t>(expr->kind));

          continue;
        }

        debug::Trace::log(debug::Category::Parser, "[Postfix] generic application rejected: invalid following token");
      } else {
        debug::Trace::log(debug::Category::Parser, "[Postfix] generic application parsing failed");
      }

      tokens.rollback_checkpoint();

      debug::Trace::log(debug::Category::Parser, "[Postfix] checkpoint rolled back, token={}", token_kind_name(tokens.kind()));
    }

    auto *info = context.operators().get(token_kind);

    if (!info || info->kind != core::OperatorKind::Postfix) {
      debug::Trace::log(debug::Category::Parser, "[Postfix] not a postfix operator, stopping token={}", static_cast<uint32_t>(token_kind));
      break;
    }

    if (!std::holds_alternative<PostfixOperation>(info->op)) {
      debug::Trace::log(debug::Category::Parser, "[Postfix] invalid postfix operation");
      return ExpressionResult::fail();
    }

    auto op = std::get<PostfixOperation>(info->op);

    debug::Trace::log(debug::Category::Parser, "[Postfix] applying postfix operation={} token={}", static_cast<uint32_t>(op), static_cast<uint32_t>(token_kind));

    switch (op) {
    case PostfixOperation::Call: expr = parse_call(expr); break;

    case PostfixOperation::IndexAccess: expr = parse_index_access(expr); break;

    case PostfixOperation::MemberAccess: expr = parse_member_access(expr); break;

    default: return ExpressionResult::fail();
    }

    if (!expr) {
      debug::Trace::log(debug::Category::Parser, "[Postfix] postfix operation failed");
      return ExpressionResult::fail();
    }

    debug::Trace::log(debug::Category::Parser, "[Postfix] postfix applied successfully, expr kind={}", static_cast<uint32_t>(expr->kind));
  }

  debug::Trace::header(debug::Category::Parser, "[Postfix] success next={}", token_kind_name(tokens.kind()));

  return ExpressionResult::ok(expr);
}
// ------------------------------------------------------------
// member access
// ------------------------------------------------------------

ast::Expression *Parser::parse_member_access(ast::Expression *base) {

  assert(base);

  auto &tokens = context.tokens();
  debug::Trace::log(debug::Category::Parser, "[MemberAccess] enter token={}", token_kind_name(tokens.kind()));

  if (!tokens.match(TokenKind::DOT)) {
    debug::Trace::log(debug::Category::Parser, "[MemberAccess] expected DOT, found={}", token_kind_name(tokens.kind()));
    return nullptr;
  }
  debug::Trace::log(debug::Category::Parser, "[MemberAccess] DOT consumed next={}", token_kind_name(tokens.kind()));

  auto member_result = parse_identifier();

  if (!member_result.is_ok()) return nullptr;

  auto *member = member_result.value();

  if (!member) return nullptr;

  auto *node = context.get_ast().alloc<ast::MemberAccessExpressionNode>(base, member);

  node->slice = base->slice;
  node->slice.extend_to(member->slice);

  return node;
}

// ------------------------------------------------------------
// unary
// ------------------------------------------------------------

Parser::ExpressionResult Parser::parse_unary_expression() {
  auto *token = context.tokens().current();

  debug::Trace::log(debug::Category::Parser, "[Unary] enter token={}", token ? static_cast<uint32_t>(token->kind()) : 0u);

  if (!token) { return parse_postfix_expression(); }

  auto *info = context.operators().get(token->desc->kind);

  if (!info || info->kind != core::OperatorKind::Prefix) {
    debug::Trace::log(debug::Category::Parser, "[Unary] dispatch postfix");
    return parse_postfix_expression();
  }

  if (!std::holds_alternative<UnaryOperation>(info->op)) { return ExpressionResult::fail(); }

  auto start = token->slice;

  context.tokens().consume();

  auto op = std::get<UnaryOperation>(info->op);

  auto operand_result = parse_unary_expression();

  if (!operand_result.is_ok()) { return ExpressionResult::fail(); }

  auto *operand = operand_result.value();

  auto *node = context.get_ast().alloc<ast::UnaryExpressionNode>(op, operand);

  node->slice = start;
  node->slice.extend_to(operand->slice);

  return ExpressionResult::ok(node);
}

// ------------------------------------------------------------
// identifier
// ------------------------------------------------------------

Parser::ExpressionResult Parser::parse_identifier_expression() {
  return parse_identifier().map([&](ast::Identifier *identifier) {
    auto *node = context.get_ast().alloc<ast::IdentifierExpressionNode>(identifier);

    node->slice = identifier->slice;

    return static_cast<ast::Expression *>(node);
  });
}
// ------------------------------------------------------------
// index access
// ------------------------------------------------------------

ast::Expression *Parser::parse_index_access(ast::Expression *base) {

  assert(base);

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::OPEN_BRACKET)) return nullptr;

  auto index_result = parse_expression();

  if (!index_result.is_ok()) return nullptr;

  auto *index = index_result.value();

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_BRACKET)) return nullptr;

  auto *node = context.get_ast().alloc<ast::IndexAccessExpressionNode>(base, index);

  node->slice = base->slice;
  node->slice.extend_to(close->slice);

  return node;
}

// ------------------------------------------------------------
// generic arguments
// ------------------------------------------------------------

std::optional<std::vector<ast::Type *>> Parser::parse_type_arguments() {
  auto result = parse_delimited_list<ast::Type *>(context, TokenKind::LESS, TokenKind::GREATER, TokenKind::COMMA, [&]() -> Match<ast::Type *> { return parse_type(); });

  if (!result.is_ok()) { return std::nullopt; }

  auto arguments = std::move(result.value());

  if (arguments.empty()) { return std::nullopt; }

  return arguments;
}

// ------------------------------------------------------------
// generic application
// ------------------------------------------------------------

ast::Expression *Parser::parse_generic_application(ast::Expression *expression) {
  assert(expression);

  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[GenericApplication] begin");

  debug::Trace::log(debug::Category::Parser, "[GenericApplication] expression kind={} token={}", ast::node_kind_name(expression->kind), token_kind_name(tokens.kind()));

  debug::Trace::log(debug::Category::Parser, "[GenericApplication] current token before arguments={}", token_kind_name(tokens.kind()));

  auto arguments = parse_type_arguments();

  debug::Trace::log(debug::Category::Parser, "[GenericApplication] current token after arguments={}", token_kind_name(tokens.kind()));

  if (!arguments) {
    debug::Trace::log(debug::Category::Parser, "[GenericApplication] FAILED to parse type arguments");

    return nullptr;
  }

  debug::Trace::log(debug::Category::Parser, "[GenericApplication] parsed {} arguments", arguments->size());

  for (size_t i = 0; i < arguments->size(); ++i) { debug::Trace::log(debug::Category::Parser, "[GenericApplication] argument[{}] kind={}", i, static_cast<uint32_t>((*arguments)[i]->kind)); }

  auto *node = context.get_ast().alloc<ast::GenericApplicationExpressionNode>(expression, std::move(*arguments));

  node->slice = expression->slice;

  if (auto *close = tokens.previous()) {
    node->slice.extend_to(close->slice);

    debug::Trace::log(debug::Category::Parser, "[GenericApplication] closing token={}", static_cast<uint32_t>(close->kind()));
  }

  debug::Trace::header(debug::Category::Parser, "[GenericApplication] success next_token={}", token_kind_name(tokens.kind()));

  return node;
}

// ------------------------------------------------------------
// call
// ------------------------------------------------------------

ast::CallExpressionNode *Parser::parse_call(ast::Expression *callee) {

  assert(callee);

  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[Call] begin");

  debug::Trace::log(debug::Category::Parser, "[Call] callee kind={} token={}", static_cast<uint32_t>(callee->kind), token_kind_name(tokens.kind()));

  if (!tokens.match(TokenKind::OPEN_PAREN)) {
    debug::Trace::log(debug::Category::Parser, "[Call] expected OPEN_PAREN, found={}", token_kind_name(tokens.kind()));

    return nullptr;
  }

  debug::Trace::log(debug::Category::Parser, "[Call] OPEN_PAREN consumed, next={}", token_kind_name(tokens.kind()));

  std::vector<ast::Expression *> args;

  while (!tokens.is_end()) {

    debug::Trace::log(debug::Category::Parser, "[Call] argument loop token={}", token_kind_name(tokens.kind()));

    if (tokens.match(TokenKind::CLOSE_PAREN)) {
      debug::Trace::log(debug::Category::Parser, "[Call] empty call or arguments finished");

      break;
    }

    auto argument_result = parse_expression();

    if (!argument_result.is_ok()) {
      debug::Trace::log(debug::Category::Parser, "[Call] failed to parse argument token={}", token_kind_name(tokens.kind()));

      return nullptr;
    }

    args.push_back(argument_result.value());

    debug::Trace::log(debug::Category::Parser, "[Call] argument parsed count={} next={}", args.size(), token_kind_name(tokens.kind()));

    if (tokens.match(TokenKind::COMMA)) {
      debug::Trace::log(debug::Category::Parser, "[Call] COMMA consumed");

      continue;
    }

    if (tokens.match(TokenKind::CLOSE_PAREN)) {
      debug::Trace::log(debug::Category::Parser, "[Call] CLOSE_PAREN consumed");

      break;
    }

    debug::Trace::log(debug::Category::Parser, "[Call] expected COMMA or CLOSE_PAREN, found={}", token_kind_name(tokens.kind()));

    return nullptr;
  }

  auto *close = tokens.previous();

  debug::Trace::log(debug::Category::Parser, "[Call] arguments complete count={} close={}", args.size(), close ? static_cast<uint32_t>(close->kind()) : 0u);

  auto *node = context.get_ast().alloc<ast::CallExpressionNode>(callee, std::move(args));

  node->slice = callee->slice;

  if (close) node->slice.extend_to(close->slice);

  debug::Trace::header(debug::Category::Parser, "[Call] success");

  return node;
}
} // namespace celestia::syntax