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

#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
#include "debug/Trace.hpp"

namespace celestia::syntax {

ast::Expression *Parser::parse_match_expression() {

  auto &tokens = context.tokens();

  auto *start = tokens.current();

  if (!tokens.match(TokenKind::MATCH)) return nullptr;

  auto value_result = parse_expression();

  if (!value_result.is_ok()) return nullptr;

  auto *value = value_result.value();

  if (!tokens.match(TokenKind::OPEN_BRACE)) return nullptr;

  tokens.skip_trivia();

  std::vector<ast::MatchArm *> arms;

  while (!tokens.is_end()) {

    if (tokens.check(TokenKind::CLOSE_BRACE)) break;

    auto pattern_result = parse_pattern();

    if (pattern_result.is_error() || pattern_result.is_no_match()) return nullptr;

    auto *pattern = pattern_result.value();

    if (!tokens.match(TokenKind::ARROW)) return nullptr;

    auto body_result = parse_expression();

    if (!body_result.is_ok()) return nullptr;

    arms.push_back(context.get_ast().alloc<ast::MatchArm>(pattern, body_result.value()));

    tokens.skip_trivia();
  }

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_BRACE)) return nullptr;

  auto *node = context.get_ast().alloc<ast::MatchExpression>(value, std::move(arms));

  node->slice = start->slice;
  node->slice.extend_to(close->slice);

  return node;
}

// ------------------------------------------------------------
// while
// ------------------------------------------------------------

ast::WhileExpression *Parser::parse_while_expression() {

  auto &tokens = context.tokens();

  auto *start = tokens.current();

  if (!tokens.match(TokenKind::WHILE_KEYWORD)) return nullptr;

  tokens.skip_trivia();

  auto condition_result = parse_expression();

  if (!condition_result.is_ok()) {
    // report error
    return nullptr;
  }

  auto *condition = condition_result.value();

  if (condition->kind == ast::NodeKind::Assignment) {
    // report error
    return nullptr;
  }

  tokens.skip_trivia();

  auto *block = parse_block_expression();

  if (!block) {
    // report error
    return nullptr;
  }

  auto *node = context.get_ast().alloc<ast::WhileExpression>(condition, block);

  node->slice = start->slice;
  node->slice.extend_to(block->slice);

  return node;
}

// ------------------------------------------------------------
// if
// ------------------------------------------------------------

ast::Expression *Parser::parse_if_expression() {

  auto &tokens = context.tokens();

  auto *start = tokens.current();

  if (!tokens.match(TokenKind::IF_KEYWORD)) return nullptr;

  tokens.skip_trivia();

  auto condition_result = parse_expression();

  if (!condition_result.is_ok()) {
    parser::diagnostics::report_expected_expression(context);
    return nullptr;
  }

  auto *condition = condition_result.value();

  if (condition->kind == ast::NodeKind::Assignment) {
    // report error
    return nullptr;
  }

  tokens.skip_trivia();

  auto *then_block = parse_block_expression();

  if (!then_block) return nullptr;

  tokens.skip_trivia();

  ast::Expression *else_block = nullptr;

  if (tokens.match(TokenKind::ELSE_KEYWORD)) {

    tokens.skip_trivia();

    if (tokens.check(TokenKind::IF_KEYWORD)) {
      else_block = parse_if_expression();
    } else {
      else_block = parse_block_expression();
    }

    if (!else_block) return nullptr;
  }

  auto *node = context.get_ast().alloc<ast::IfExpression>(condition, then_block, else_block);

  node->slice = start->slice;

  if (else_block)
    node->slice.extend_to(else_block->slice);
  else
    node->slice.extend_to(then_block->slice);

  return node;
}

// ------------------------------------------------------------
// block
// ------------------------------------------------------------

ast::BlockExpression *Parser::parse_block_expression() {

  auto &tokens = context.tokens();

  auto *open = tokens.current();

  if (!tokens.match(TokenKind::OPEN_BRACE)) return nullptr;

  auto start = open->slice;

  tokens.skip_trivia();

  auto result = parse_block_items();

  if (!result.is_ok()) return nullptr;

  auto parsed = std::move(result.value());

  ast::Expression *value = nullptr;
  std::vector<ast::BlockItem *> items;

  // `_` means that the block has no value.
  if (tokens.match(TokenKind::UNDERSCORE)) {

    tokens.skip_trivia();

    auto *close = tokens.current();

    if (!tokens.match(TokenKind::CLOSE_BRACE)) return nullptr;

    auto end = close->slice;

    for (auto *node : parsed) {

      if (dynamic_cast<ast::Expression *>(node)) {

        auto *expr = static_cast<ast::Expression *>(node);

        items.push_back(context.get_ast().alloc<ast::ExpressionStatement>(expr));

        continue;
      }

      items.push_back(static_cast<ast::BlockItem *>(node));
    }

    auto *block = context.get_ast().alloc<ast::BlockExpression>(std::move(items), value);

    block->slice = start;
    block->slice.extend_to(end);

    return block;
  }

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_BRACE)) return nullptr;

  auto end = close->slice;

  if (!parsed.empty()) {

    auto *last = parsed.back();

    if (dynamic_cast<ast::Expression *>(last)) {

      value = static_cast<ast::Expression *>(last);

      parsed.pop_back();
    }
  }

  for (auto *node : parsed) {

    if (dynamic_cast<ast::Expression *>(node)) {

      auto *expr = static_cast<ast::Expression *>(node);

      items.push_back(context.get_ast().alloc<ast::ExpressionStatement>(expr));

      continue;
    }

    items.push_back(static_cast<ast::BlockItem *>(node));
  }

  auto *block = context.get_ast().alloc<ast::BlockExpression>(std::move(items), value);

  block->slice = start;
  block->slice.extend_to(end);

  return block;
}

// ------------------------------------------------------------
// block item recovery
// ------------------------------------------------------------

void Parser::synchronize_block_item() {
  auto &tokens = context.tokens();

  int parentheses = 0;
  int brackets = 0;
  int braces = 0;

  while (!tokens.is_end()) {
    const auto kind = tokens.kind();

    if (parentheses == 0 && brackets == 0 && braces == 0) {
      // These tokens belong to the enclosing block or to the next item.
      if (kind == TokenKind::CLOSE_BRACE || kind == TokenKind::UNDERSCORE)
        return;

      // A declaration parser may already have synchronized to the next
      // declaration. Keep that token for the next BlockItems iteration.
      if (is_declaration_start(kind))
        return;

      if (kind == TokenKind::NEW_LINE) {
        tokens.consume();
        tokens.skip_trivia();
        return;
      }
    }

    switch (kind) {
    case TokenKind::OPEN_PAREN:
      ++parentheses;
      break;

    case TokenKind::CLOSE_PAREN:
      if (parentheses > 0)
        --parentheses;
      break;

    case TokenKind::OPEN_BRACKET:
      ++brackets;
      break;

    case TokenKind::CLOSE_BRACKET:
      if (brackets > 0)
        --brackets;
      break;

    case TokenKind::OPEN_BRACE:
      ++braces;
      break;

    case TokenKind::CLOSE_BRACE:
      if (braces > 0)
        --braces;
      else
        return;
      break;

    default:
      break;
    }

    tokens.consume();
  }
}

// ------------------------------------------------------------
// block items
// ------------------------------------------------------------

Match<std::vector<ast::BlockItem *>> Parser::parse_block_items() {
  auto &tokens = context.tokens();

  debug::Trace::header(
      debug::Category::Parser,
      "[BlockItems] begin token={}",
      static_cast<uint32_t>(tokens.kind()));

  std::vector<ast::BlockItem *> items;

  while (!tokens.is_end()) {
    tokens.skip_trivia();

    if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::UNDERSCORE))
      break;

    const auto item_start = tokens.position();

    debug::Trace::log(
        debug::Category::Parser,
        "[BlockItems] item begin token={}",
        static_cast<uint32_t>(tokens.kind()));

    ast::BlockItem *item = nullptr;
    auto declaration = parse_declaration();

    debug::Trace::log(
        debug::Category::Parser,
        "[BlockItems] declaration status={} token={}",
        declaration.is_ok() ? "ok" : (declaration.is_error() ? "error" : "no-match"),
        static_cast<uint32_t>(tokens.kind()));

    if (declaration.is_ok()) {
      item = declaration.value();
    } else if (declaration.is_error()) {
      debug::Trace::log(
          debug::Category::Parser,
          "[BlockItems] declaration failed; recovering token={}",
          static_cast<uint32_t>(tokens.kind()));

      // Do not let a broken declaration consume the rest of the block.
      // Also guarantee progress if the declaration parser failed without
      // consuming anything.
      if (tokens.position() == item_start &&
          !tokens.check(TokenKind::CLOSE_BRACE) &&
          !tokens.check(TokenKind::UNDERSCORE) &&
          !tokens.is_end()) {
        tokens.consume();
      }

      synchronize_block_item();
      continue;
    } else {
      auto statement = parse_statement();

      if (statement.is_ok()) {
        item = statement.value();
      } else if (statement.is_error()) {
        debug::Trace::log(
            debug::Category::Parser,
            "[BlockItems] statement failed token={}",
            static_cast<uint32_t>(tokens.kind()));

        synchronize_block_item();
        continue;
      } else {
        auto expression = parse_expression();

        if (expression.is_ok()) {
          item = expression.value();
        } else {
          debug::Trace::log(
              debug::Category::Parser,
              "[BlockItems] expression {} token={}",
              expression.is_error() ? "failed" : "not recognized",
              static_cast<uint32_t>(tokens.kind()));

          if (expression.is_no_match())
            parser::diagnostics::report_unexpected(context);

          if (tokens.position() == item_start &&
              !tokens.check(TokenKind::CLOSE_BRACE) &&
              !tokens.check(TokenKind::UNDERSCORE) &&
              !tokens.is_end()) {
            tokens.consume();
          }

          synchronize_block_item();
          continue;
        }
      }
    }

    items.push_back(item);

    // A block item is separated by a newline. The closing brace and '_'
    // terminate the item list without requiring a separator.
    if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::UNDERSCORE))
      break;

    if (!tokens.match(TokenKind::NEW_LINE)) {
      debug::Trace::log(
          debug::Category::Parser,
          "[BlockItems] expected newline, found={}",
          static_cast<uint32_t>(tokens.kind()));

      parser::diagnostics::report_expected(context, TokenKind::NEW_LINE);
      synchronize_block_item();
      continue;
    }

    tokens.skip_trivia();
  }

  return Match<std::vector<ast::BlockItem *>>::ok(std::move(items));
}

// ------------------------------------------------------------
// expression
// ------------------------------------------------------------

Match<ast::Expression *> Parser::parse_expression() {
  auto &tokens = context.tokens();
  const auto start = tokens.position();

  debug::Trace::log(debug::Category::Parser, "[Expression] enter token={}", static_cast<uint32_t>(tokens.kind()));

  auto *lhs = parse_unary_expression();
  if (!lhs) {
    debug::Trace::log(debug::Category::Parser, "[Expression] unary failed token={}", static_cast<uint32_t>(tokens.kind()));

    return tokens.position() == start
               ? Match<ast::Expression *>::no_match()
               : Match<ast::Expression *>::fail();
  }

  auto *result = parse_binary_expression(0, lhs);
  debug::Trace::log(debug::Category::Parser, "[Expression] exit success={} next={}", result != nullptr, static_cast<uint32_t>(tokens.kind()));

  if (!result)
    return Match<ast::Expression *>::fail();

  return Match<ast::Expression *>::ok(result);
}

// ------------------------------------------------------------
// grouped expression
// ------------------------------------------------------------

ast::Expression *Parser::parse_grouped_expression() {

  auto &tokens = context.tokens();

  auto *open = tokens.current();

  if (!tokens.match(TokenKind::OPEN_PAREN)) return nullptr;

  auto expr_result = parse_expression();

  if (!expr_result.is_ok()) return nullptr;

  auto *expr = expr_result.value();

  auto *close = tokens.current();

  if (!tokens.match(TokenKind::CLOSE_PAREN)) return nullptr;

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

  return expr;
}

// ------------------------------------------------------------
// primary
// ------------------------------------------------------------

ast::Expression *Parser::parse_primary_expression() {

  auto *token = context.tokens().current();

  if (!token) return nullptr;

  switch (token->desc->kind) {

  case TokenKind::NUMBER_LITERAL: return parse_number_literal();

  case TokenKind::STRING_LITERAL: return parse_string_literal();

  case TokenKind::TRUE:
  case TokenKind::FALSE: return parse_literal_expression();

  case TokenKind::NULL_LITERAL: {
    auto *literal = context.tokens().match(TokenKind::NULL_LITERAL);
    if (!literal) return nullptr;
    auto *node = context.get_ast().alloc<ast::NullLiteral>();
    node->slice = literal->slice;
    return node;
  }

  case TokenKind::IDENTIFIER: return parse_identifier_expression();

  case TokenKind::OPEN_PAREN: return parse_grouped_expression();

  case TokenKind::OPEN_BRACKET: return parse_array_literal();

  case TokenKind::OPEN_BRACE: return parse_block_expression();

  case TokenKind::IF_KEYWORD: return parse_if_expression();

  case TokenKind::WHILE_KEYWORD: return parse_while_expression();

  case TokenKind::MATCH: return parse_match_expression();

  default: return nullptr;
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

    auto *right = parse_unary_expression();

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

ast::Expression *Parser::parse_postfix_expression() {
  auto &tokens = context.tokens();
  debug::Trace::log(debug::Category::Parser, "[Postfix] enter token={}", static_cast<uint32_t>(tokens.kind()));

  auto *expr = parse_primary_expression();

  if (!expr) {
    debug::Trace::log(debug::Category::Parser, "[Postfix] primary failed token={}", static_cast<uint32_t>(tokens.kind()));
    return nullptr;
  }
  debug::Trace::log(debug::Category::Parser, "[Postfix] primary ok next={}", static_cast<uint32_t>(tokens.kind()));

  while (true) {

    auto &tokens = context.tokens();

    auto *token = tokens.current();

    if (!token) break;

    /*
     * expression<T, U>
     *
     * A aplicação genérica é uma expressão postfix independente.
     * A chamada, quando existir, será processada na próxima iteração.
     */
    if (token->desc->kind == TokenKind::LESS) {
      tokens.add_checkpoint();

      auto *generic = parse_generic_application(expr);

      if (generic) {
        auto *next = tokens.current();
        const auto next_kind = next ? next->desc->kind : TokenKind::EndOfFile;
        auto *operator_info = next ? context.operators().get(next_kind) : nullptr;

        const bool valid_follow = next_kind == TokenKind::OPEN_PAREN || next_kind == TokenKind::DOT || next_kind == TokenKind::OPEN_BRACKET || next_kind == TokenKind::COMMA ||
                                  next_kind == TokenKind::CLOSE_PAREN || next_kind == TokenKind::CLOSE_BRACKET || next_kind == TokenKind::CLOSE_BRACE || next_kind == TokenKind::NEW_LINE ||
                                  next_kind == TokenKind::EndOfFile || (operator_info && operator_info->kind == core::OperatorKind::Infix);

        if (valid_follow) {
          tokens.discard_checkpoint();
          expr = generic;
          continue;
        }
      }

      tokens.rollback_checkpoint();
    }

    auto *info = context.operators().get(token->desc->kind);
    debug::Trace::log(debug::Category::Parser, "[Postfix] inspect token={} operator={}", static_cast<uint32_t>(token->kind()), info != nullptr);

    if (!info || info->kind != core::OperatorKind::Postfix) break;

    if (!std::holds_alternative<PostfixOperation>(info->op)) return nullptr;

    auto op = std::get<PostfixOperation>(info->op);
    debug::Trace::log(debug::Category::Parser, "[Postfix] dispatch operation={}", static_cast<uint32_t>(op));

    // Cada parser de postfix consome seu próprio token:
    // parse_call() consome '(', parse_index_access() consome '['
    // e parse_member_access() consome '.'.

    switch (op) {

    case PostfixOperation::Call: expr = parse_call(expr); break;

    case PostfixOperation::IndexAccess: expr = parse_index_access(expr); break;

    case PostfixOperation::MemberAccess: expr = parse_member_access(expr); break;

    default: return nullptr;
    }

    if (!expr) {
      debug::Trace::log(debug::Category::Parser, "[Postfix] operation failed token={}", static_cast<uint32_t>(tokens.kind()));
      return nullptr;
    }
  }

  debug::Trace::log(debug::Category::Parser, "[Postfix] exit next={}", static_cast<uint32_t>(tokens.kind()));
  return expr;
}

// ------------------------------------------------------------
// member access
// ------------------------------------------------------------

ast::Expression *Parser::parse_member_access(ast::Expression *base) {

  assert(base);

  auto &tokens = context.tokens();
  debug::Trace::log(debug::Category::Parser, "[MemberAccess] enter token={}", static_cast<uint32_t>(tokens.kind()));

  if (!tokens.match(TokenKind::DOT)) {
    debug::Trace::log(debug::Category::Parser, "[MemberAccess] expected DOT, found={}", static_cast<uint32_t>(tokens.kind()));
    return nullptr;
  }
  debug::Trace::log(debug::Category::Parser, "[MemberAccess] DOT consumed next={}", static_cast<uint32_t>(tokens.kind()));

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

ast::Expression *Parser::parse_unary_expression() {

  auto *token = context.tokens().current();
  debug::Trace::log(debug::Category::Parser, "[Unary] enter token={}", token ? static_cast<uint32_t>(token->kind()) : 0u);

  if (!token) return parse_postfix_expression();

  auto *info = context.operators().get(token->desc->kind);

  if (!info || info->kind != core::OperatorKind::Prefix) {
    debug::Trace::log(debug::Category::Parser, "[Unary] dispatch postfix");
    return parse_postfix_expression();
  }

  if (!std::holds_alternative<UnaryOperation>(info->op)) return nullptr;

  auto start = token->slice;

  context.tokens().consume();

  auto op = std::get<UnaryOperation>(info->op);

  auto *operand = parse_unary_expression();

  if (!operand) return nullptr;

  auto *node = context.get_ast().alloc<ast::UnaryExpressionNode>(op, operand);

  node->slice = start;
  node->slice.extend_to(operand->slice);

  return node;
}

// ------------------------------------------------------------
// identifier
// ------------------------------------------------------------

ast::Expression *Parser::parse_identifier_expression() {

  auto result = parse_identifier();

  if (!result.is_ok()) return nullptr;

  auto *identifier = result.value();

  auto *node = context.get_ast().alloc<ast::IdentifierExpressionNode>(identifier);

  node->slice = identifier->slice;

  return node;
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

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::LESS)) return std::nullopt;

  std::vector<ast::Type *> arguments;

  while (!tokens.is_end()) {
    auto type_result = parse_type();

    if (!type_result.is_ok()) return std::nullopt;

    arguments.push_back(type_result.value());

    if (tokens.match(TokenKind::GREATER)) return arguments;

    if (!tokens.match(TokenKind::COMMA)) return std::nullopt;
  }

  return std::nullopt;
}

// ------------------------------------------------------------
// generic application
// ------------------------------------------------------------

ast::Expression *Parser::parse_generic_application(ast::Expression *expression) {
  assert(expression);

  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[GenericApplication] begin token={}", static_cast<uint32_t>(tokens.kind()));

  auto arguments = parse_type_arguments();

  if (!arguments) {
    debug::Trace::log(debug::Category::Parser, "[GenericApplication] failed token={}", static_cast<uint32_t>(tokens.kind()));
    return nullptr;
  }

  debug::Trace::log(debug::Category::Parser, "[GenericApplication] parsed {} arguments", arguments->size());

  auto *node = context.get_ast().alloc<ast::GenericApplicationExpressionNode>(expression, std::move(*arguments));

  node->slice = expression->slice;

  if (auto *close = tokens.previous()) node->slice.extend_to(close->slice);

  debug::Trace::header(debug::Category::Parser, "[GenericApplication] success");

  return node;
}

// ------------------------------------------------------------
// call
// ------------------------------------------------------------

ast::CallExpressionNode *Parser::parse_call(ast::Expression *callee) {

  assert(callee);

  auto &tokens = context.tokens();

  debug::Trace::header(debug::Category::Parser, "[Call] begin");

  debug::Trace::log(debug::Category::Parser, "[Call] callee kind={} token={}", static_cast<uint32_t>(callee->kind), static_cast<uint32_t>(tokens.kind()));

  if (!tokens.match(TokenKind::OPEN_PAREN)) {
    debug::Trace::log(debug::Category::Parser, "[Call] expected OPEN_PAREN, found={}", static_cast<uint32_t>(tokens.kind()));

    return nullptr;
  }

  debug::Trace::log(debug::Category::Parser, "[Call] OPEN_PAREN consumed, next={}", static_cast<uint32_t>(tokens.kind()));

  std::vector<ast::Expression *> args;

  while (!tokens.is_end()) {

    debug::Trace::log(debug::Category::Parser, "[Call] argument loop token={}", static_cast<uint32_t>(tokens.kind()));

    if (tokens.match(TokenKind::CLOSE_PAREN)) {
      debug::Trace::log(debug::Category::Parser, "[Call] empty call or arguments finished");

      break;
    }

    auto argument_result = parse_expression();

    if (!argument_result.is_ok()) {
      debug::Trace::log(debug::Category::Parser, "[Call] failed to parse argument token={}", static_cast<uint32_t>(tokens.kind()));

      return nullptr;
    }

    args.push_back(argument_result.value());

    debug::Trace::log(debug::Category::Parser, "[Call] argument parsed count={} next={}", args.size(), static_cast<uint32_t>(tokens.kind()));

    if (tokens.match(TokenKind::COMMA)) {
      debug::Trace::log(debug::Category::Parser, "[Call] COMMA consumed");

      continue;
    }

    if (tokens.match(TokenKind::CLOSE_PAREN)) {
      debug::Trace::log(debug::Category::Parser, "[Call] CLOSE_PAREN consumed");

      break;
    }

    debug::Trace::log(debug::Category::Parser, "[Call] expected COMMA or CLOSE_PAREN, found={}", static_cast<uint32_t>(tokens.kind()));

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