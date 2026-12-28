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
#include "celestia/frontend/ast/types/GenericType.hpp"
#include "celestia/frontend/ast/types/NamedType.hpp"

#include "celestia/frontend/ast/expression/BlockExpression.hpp"
#include "celestia/frontend/ast/expression/IfExpression.hpp"
#include "celestia/frontend/ast/expression/MatchExpression.hpp"
#include "celestia/frontend/ast/expression/WhileExpression.hpp"

#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"

#include "celestia/frontend/syntax/parser/Panic.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"
#include <iostream>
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

  // Debug: token inicial da condição.
  auto *condition_start = tokens.current();

  std::cerr << "[Parser] IF condition begins at: ";

  if (condition_start) {
    std::cerr << token_kind_name(condition_start->kind());
  } else {
    std::cerr << "EOF";
  }

  std::cerr << '\n';

  auto condition_result = parse_expression();

  if (!condition_result.is_ok()) {
    auto *token = tokens.current();

    std::cerr << "[Parser] Failed to parse if condition at token: ";

    if (token) {
      std::cerr << token_kind_name(token->kind());
    } else {
      std::cerr << "EOF";
    }

    std::cerr << '\n';

    return ExpressionResult::fail();
  }

  auto *condition = condition_result.value();

  // Debug: token após a condição.
  auto *next_token = tokens.current();

  std::cerr << "[Parser] IF condition parsed. Next token: ";

  if (next_token) {
    std::cerr << token_kind_name(next_token->kind());
  } else {
    std::cerr << "EOF";
  }

  std::cerr << '\n';

  if (condition->kind == ast::NodeKind::Assignment) { return ExpressionResult::fail(); }

  tokens.skip_trivia();

  auto then_result = parse_block_expression();

  if (!then_result.is_ok()) {
    std::cerr << "[Parser] Failed to parse IF then block\n";
    return ExpressionResult::fail();
  }

  auto *then_block = then_result.value();

  ast::Expression *else_block = nullptr;

  tokens.add_checkpoint();
  tokens.skip_trivia();

  if (tokens.match(TokenKind::ELSE_KEYWORD)) {
    tokens.discard_checkpoint();
    tokens.skip_trivia();

    auto else_result = tokens.check(TokenKind::IF_KEYWORD) ? parse_if_expression() : parse_block_expression();

    if (!else_result.is_ok()) {
      std::cerr << "[Parser] Failed to parse IF else block\n";
      return ExpressionResult::fail();
    }

    else_block = else_result.value();
  } else {
    tokens.rollback_checkpoint();
  }

  auto *node = context.get_ast().alloc<ast::IfExpression>(condition, then_block, else_block);

  node->keyword_slice = start->slice;
  node->slice = start->slice;

  if (else_block) {
    node->slice.extend_to(else_block->slice);
  } else {
    node->slice.extend_to(then_block->slice);
  }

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

  std::vector<ast::BlockItem *> items;

  while (!tokens.is_end()) {
    tokens.skip_trivia();

    if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::UNDERSCORE)) break;

    const auto item_start = tokens.position();

    ast::BlockItem *item = nullptr;

    // Dispatch return statements before speculative declaration parsing.
    // This keeps statement keywords out of the declaration parser entirely.
    if (tokens.check(TokenKind::RETURN_KEYWORD)) {
      auto statement = parse_return_statement();
      if (!statement.is_ok()) {
        Panic::synchronize_block_item(context);
        continue;
      }
      item = statement.value();
    } else {
      auto declaration = parse_declaration();

      if (declaration.is_ok()) {
        item = declaration.value();
      } else if (declaration.is_error()) {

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

          Panic::synchronize_block_item(context);
          continue;
        } else {
          auto expression = parse_expression();

          if (expression.is_ok()) {
            item = expression.value();
          } else {

            if (expression.is_no_match()) parser::diagnostics::report_unexpected(context);

            if (tokens.position() == item_start && !tokens.check(TokenKind::CLOSE_BRACE) && !tokens.check(TokenKind::UNDERSCORE) && !tokens.is_end()) { tokens.consume(); }

            Panic::synchronize_block_item(context);
            continue;
          }
        }
      }
    }

    items.push_back(item);

    // A block item is separated by a newline. The closing brace and '_'
    // terminate the item list without requiring a separator.
    if (tokens.check(TokenKind::CLOSE_BRACE) || tokens.check(TokenKind::UNDERSCORE)) break;

    if (!tokens.match(TokenKind::NEW_LINE)) {

      parser::diagnostics::report_expected(context, TokenKind::NEW_LINE);
      Panic::synchronize_block_item(context);
      continue;
    }

    tokens.skip_trivia();
  }

  return Match<std::vector<ast::BlockItem *>>::ok(std::move(items));
}

Match<ast::Expression *> Parser::parse_expression() {
  auto *start = context.tokens().current();

  std::cerr << "[Expression] Begin: " << (start ? token_kind_name(start->kind()) : "EOF") << '\n';

  auto lhs_result = parse_unary_expression();

  if (!lhs_result.is_ok()) {
    std::cerr << "[Expression] Unary failed\n";
    return lhs_result;
  }

  auto *lhs = lhs_result.value();

  auto *result = parse_binary_expression(0, lhs);

  if (!result) {
    std::cerr << "[Expression] Binary failed\n";
    return Match<ast::Expression *>::fail();
  }

  auto *next = context.tokens().current();

  std::cerr << "[Expression] Success. Next token: " << (next ? token_kind_name(next->kind()) : "EOF") << '\n';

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

  std::cerr << "[Primary] token: " << (token ? token_kind_name(token->kind()) : "EOF") << '\n';

  if (!token) return ExpressionResult::no_match();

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

  default: std::cerr << "[Primary] No matching expression\n"; return ExpressionResult::no_match();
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

    auto right_result = parse_unary_expression();

    if (!right_result.is_ok()) { return nullptr; }

    auto *right = right_result.value();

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

  std::cerr << "[Postfix] Begin\n";

  auto primary_result = parse_primary_expression();

  if (!primary_result.is_ok()) {
    std::cerr << "[Postfix] Primary failed. Result: ";

    if (primary_result.is_no_match()) {
      std::cerr << "NoMatch";
    } else {
      std::cerr << "Error";
    }

    std::cerr << '\n';
    return primary_result;
  }

  auto *expr = primary_result.value();

  std::cerr << "[Postfix] Primary succeeded\n";

  while (true) {
    auto *token = tokens.current();

    if (!token) break;

    const auto token_kind = token->desc->kind;

    if (token_kind == TokenKind::LESS) {
      const auto diagnostic_checkpoint = context.diagnostics().checkpoint();
      tokens.add_checkpoint();

      auto *generic = parse_generic_application(expr);

      if (generic) {
        auto *next = tokens.current();
        const auto next_kind = next ? next->desc->kind : TokenKind::EndOfFile;
        auto *operator_info = next ? context.operators().get(next_kind) : nullptr;

        const bool valid_follow = next_kind == TokenKind::OPEN_PAREN || next_kind == TokenKind::DOT || next_kind == TokenKind::OPEN_BRACKET || next_kind == TokenKind::COMMA ||
                                  next_kind == TokenKind::CLOSE_PAREN || next_kind == TokenKind::CLOSE_BRACKET || next_kind == TokenKind::CLOSE_BRACE || next_kind == TokenKind::OPEN_BRACE ||
                                  next_kind == TokenKind::NEW_LINE || next_kind == TokenKind::EndOfFile || (operator_info && operator_info->kind == core::OperatorKind::Infix);

        if (valid_follow) {
          tokens.discard_checkpoint();

          if (next_kind == TokenKind::OPEN_BRACE) {
            auto *application = dynamic_cast<ast::GenericApplicationExpressionNode *>(generic);

            auto *identifier = application ? dynamic_cast<ast::IdentifierExpressionNode *>(application->expression) : nullptr;

            if (identifier) {
              auto *type = context.get_ast().alloc<ast::GenericType>(identifier->name, application->arguments);

              type->slice = generic->slice;

              auto literal = parse_struct_literal(static_cast<ast::Type *>(type));

              if (!literal.is_ok()) {
                std::cerr << "[Postfix] Generic struct literal failed\n";
                return ExpressionResult::fail();
              }

              expr = literal.value();
              continue;
            }
          }

          expr = generic;
          continue;
        }
      }

      tokens.rollback_checkpoint();
      context.diagnostics().rollback(diagnostic_checkpoint);
    }

    auto *info = context.operators().get(token_kind);

    if (!info || info->kind != core::OperatorKind::Postfix) break;

    if (!std::holds_alternative<PostfixOperation>(info->op)) {
      std::cerr << "[Postfix] Invalid postfix operation\n";
      return ExpressionResult::fail();
    }

    auto op = std::get<PostfixOperation>(info->op);

    switch (op) {
    case PostfixOperation::Call: expr = parse_call(expr); break;

    case PostfixOperation::IndexAccess: expr = parse_index_access(expr); break;

    case PostfixOperation::MemberAccess: expr = parse_member_access(expr); break;

    default: return ExpressionResult::fail();
    }

    if (!expr) {
      std::cerr << "[Postfix] Postfix operation failed\n";
      return ExpressionResult::fail();
    }
  }

  std::cerr << "[Postfix] Success\n";

  return ExpressionResult::ok(expr);
}
// ------------------------------------------------------------
// member access
// ------------------------------------------------------------

ast::Expression *Parser::parse_member_access(ast::Expression *base) {

  assert(base);

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::DOT)) { return nullptr; }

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

  if (!token) { return parse_postfix_expression(); }

  auto *info = context.operators().get(token->desc->kind);

  if (!info || info->kind != core::OperatorKind::Prefix) { return parse_postfix_expression(); }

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
  
  auto &tokens = context.tokens();

  auto name_result = parse_name();

  if (!name_result.is_ok()) {
    return name_result.map([](ast::NameNode *) -> ast::Expression * { return nullptr; });
  }

  auto *name = name_result.value();

  if (tokens.check(TokenKind::OPEN_BRACE)) {
    auto *type = context.get_ast().alloc<ast::NamedType>(name);
    type->slice = name->slice;

    auto struct_result = parse_struct_literal(type);

    if (struct_result.is_ok() || struct_result.is_error()) { return struct_result; }
  }

  auto *node = context.get_ast().alloc<ast::IdentifierExpressionNode>(name);

  node->slice = name->slice;

  return ExpressionResult::ok(static_cast<ast::Expression *>(node));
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

  auto arguments = parse_type_arguments();

  if (!arguments) { return nullptr; }

  for (size_t i = 0; i < arguments->size(); ++i) {}

  auto *node = context.get_ast().alloc<ast::GenericApplicationExpressionNode>(expression, std::move(*arguments));

  node->slice = expression->slice;

  if (auto *close = tokens.previous()) { node->slice.extend_to(close->slice); }

  return node;
}

// ------------------------------------------------------------
// call
// ------------------------------------------------------------

ast::CallExpressionNode *Parser::parse_call(ast::Expression *callee) {

  assert(callee);

  auto &tokens = context.tokens();

  if (!tokens.match(TokenKind::OPEN_PAREN)) { return nullptr; }

  std::vector<ast::Expression *> args;

  while (!tokens.is_end()) {

    if (tokens.match(TokenKind::CLOSE_PAREN)) { break; }

    auto argument_result = parse_expression();

    if (!argument_result.is_ok()) { return nullptr; }

    args.push_back(argument_result.value());

    if (tokens.match(TokenKind::COMMA)) { continue; }

    if (tokens.match(TokenKind::CLOSE_PAREN)) { break; }

    return nullptr;
  }

  auto *close = tokens.previous();

  auto *node = context.get_ast().alloc<ast::CallExpressionNode>(callee, std::move(args));

  node->slice = callee->slice;

  if (close) node->slice.extend_to(close->slice);

  return node;
}
} // namespace celestia::syntax