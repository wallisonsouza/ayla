#include "celestia/frontend/semantic/resolver/Resolver.hpp"
#include "debug/Trace.hpp"

namespace celestia::semantic {

void Resolver::resolve_block(hir::BlockExpression &node) {
  if (node.scope.is_valid()) stack.push(node.scope);

  for (const auto &item : node.items) {
    std::visit(
        [this](auto id) {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            resolve_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            resolve_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            resolve_expression(id);
        },
        item.value);
  }

  resolve_expression(node.value);
  if (node.scope.is_valid()) stack.pop();
}

void Resolver::resolve_expression(hir::ExprId id) {

  if (!id.is_valid()) return;

  auto &expression = hir_.expressions.get(id);

  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
          node.symbol = require_symbol(node.name, stack.current());
          if (node.symbol.is_valid()) { debug::Trace::log(debug::Category::Resolver, "Identifier '{}' -> symbol {}", node.name.text, node.symbol.index()); }
        } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
          resolve_expression(node.lhs);
          resolve_expression(node.rhs);
        } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
          resolve_expression(node.operand);
        }

        else if constexpr (std::is_same_v<T, hir::GenericApplicationExpression>) {
          resolve_expression(node.expression);

          for (const auto argument : node.arguments) resolve_type(argument);

        } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
          resolve_expression(node.callee);

          for (const auto argument : node.arguments) resolve_expression(argument);

          // Generic applications wrap the callable expression. Unwrap them
          // before copying the resolved symbol onto the call.
          hir::ExprId target = node.callee;
          while (target.is_valid()) {
            auto &callee = hir_.expressions.get(target);
            if (auto *application = std::get_if<hir::GenericApplicationExpression>(&callee)) {
              target = application->expression;
              continue;
            }
            if (auto *identifier = std::get_if<hir::IdentifierExpression>(&callee))
              node.symbol = identifier->symbol;
            else if (auto *member = std::get_if<hir::MemberAccessExpression>(&callee))
              node.symbol = member->symbol;
            break;
          }
        }

        else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
          resolve_expression(node.target);
          resolve_expression(node.value);
        } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
          // The member itself is resolved after the base expression's type is known.
          resolve_expression(node.base);
        } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
          resolve_expression(node.base);
          resolve_expression(node.index);
        } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
          resolve_expression(node.condition);
          resolve_expression(node.then_branch);
          resolve_expression(node.else_branch);
        } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
          resolve_expression(node.condition);
          resolve_expression(node.body);
        }

        else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
          resolve_block(node);
        }

        else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
          for (const auto element : node.elements) resolve_expression(element);
        }

        else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {

          for (const auto &field : node.fields) resolve_expression(field.value);
        }

        else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
          resolve_type(node.type_expression);
          for (const auto &field : node.fields) resolve_expression(field.value);
        }

        else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
          resolve_expression(node.value);
          for (auto &arm : node.arms) {
            if (arm.scope.is_valid()) stack.push(arm.scope);
            resolve_pattern(arm.pattern);
            resolve_expression(arm.body);
            if (arm.scope.is_valid()) stack.pop();
          }
        }
      },
      expression);
}

} // namespace celestia::semantic
