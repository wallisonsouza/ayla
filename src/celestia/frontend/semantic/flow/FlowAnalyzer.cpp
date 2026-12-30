#include "FlowAnalyzer.hpp"

#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/types/type.hpp"

#include <algorithm>
#include <functional>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

FlowAnalyzer::FlowAnalyzer(SemanticContext &context) : context(context), hir_(*context.unit.hir) {}

FlowResult FlowAnalyzer::analyze(hir::ExprId id) { return analyze_expression(id); }

bool FlowAnalyzer::has_value_return(hir::ExprId root) const {
  std::function<bool(hir::ExprId)> expression;
  std::function<bool(hir::StmtId)> statement;

  statement = [&](hir::StmtId id) {
    if (!id.is_valid()) return false;
    return std::visit(
        [&](const auto &node) -> bool {
          using T = std::decay_t<decltype(node)>;
          if constexpr (std::is_same_v<T, hir::ReturnStatement>) {
            return node.value.is_valid();
          } else if constexpr (std::is_same_v<T, hir::ExpressionStatement>) {
            return expression(node.expression);
          }
          return false;
        },
        hir_.statements.get(id));
  };

  expression = [&](hir::ExprId id) {
    if (!id.is_valid()) return false;
    return std::visit(
        [&](const auto &node) -> bool {
          using T = std::decay_t<decltype(node)>;
          if constexpr (std::is_same_v<T, hir::EnumVariantExpression>) {
            for (auto argument : node.arguments) if (expression(argument)) return true;
          } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
            return expression(node.lhs) || expression(node.rhs);
          } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
            return expression(node.operand);
          } else if constexpr (std::is_same_v<T, hir::GenericApplicationExpression>) {
            return expression(node.expression);
          } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
            if (expression(node.callee)) return true;
            for (auto argument : node.arguments) if (expression(argument)) return true;
          } else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
            return expression(node.target) || expression(node.value);
          } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
            return expression(node.base);
          } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
            return expression(node.base) || expression(node.index);
          } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
            return expression(node.condition) || expression(node.then_branch) || expression(node.else_branch);
          } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
            return expression(node.condition) || expression(node.body);
          } else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
            for (const auto &item : node.items) {
              const bool found = std::visit(
                  [&](auto item_id) -> bool {
                    using I = decltype(item_id);
                    if constexpr (std::is_same_v<I, hir::StmtId>) return statement(item_id);
                    else if constexpr (std::is_same_v<I, hir::ExprId>) return expression(item_id);
                    // Nested function declarations own an independent return context.
                    else return false;
                  },
                  item.value);
              if (found) return true;
            }
            return expression(node.value);
          } else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
            for (auto element : node.elements) if (expression(element)) return true;
          } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
            for (const auto &field : node.fields) if (expression(field.key) || expression(field.value)) return true;
          } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
            for (const auto &field : node.fields) if (expression(field.value)) return true;
          } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
            if (expression(node.value)) return true;
            for (const auto &arm : node.arms) if (expression(arm.body)) return true;
          }
          return false;
        },
        hir_.expressions.get(id));
  };

  return expression(root);
}

FlowResult FlowAnalyzer::analyze(hir::StmtId id) { return analyze_statement(id); }

void FlowAnalyzer::append(FlowResult &flow, FlowResult next) {
  flow.returns |= next.returns;
  flow.diverges |= next.diverges;
  flow.breaks |= next.breaks;
  flow.continues |= next.continues;

  if (flow.falls_through && next.falls_through && !has_slice(flow.missing_return_slice)) { flow.missing_return_slice = next.missing_return_slice; }

  flow.falls_through &= next.falls_through;
}

bool FlowAnalyzer::has_slice(SourceSlice slice) const { return slice.end.offset > slice.begin.offset; }

SourceSlice FlowAnalyzer::get_expression_slice(hir::ExprId id) const {
  if (!id.is_valid()) return {};

  return std::visit([](const auto &node) -> SourceSlice { return node.info.slice; }, hir_.expressions.get(id));
}

SourceSlice FlowAnalyzer::get_item_slice(const hir::BlockItem &item) const {
  return std::visit(
      [this](auto id) -> SourceSlice {
        using T = decltype(id);

        if constexpr (std::is_same_v<T, hir::DeclId>) {
          return std::visit([](const auto &node) -> SourceSlice { return node.info.slice; }, hir_.declarations.get(id));

        } else if constexpr (std::is_same_v<T, hir::StmtId>) {
          return std::visit([](const auto &node) -> SourceSlice { return node.info.slice; }, hir_.statements.get(id));

        } else if constexpr (std::is_same_v<T, hir::ExprId>) {
          return get_expression_slice(id);
        }

        return {};
      },
      item.value);
}

FlowResult FlowAnalyzer::analyze_item(const hir::BlockItem &item) {
  return std::visit(
      [this](auto id) -> FlowResult {
        using T = decltype(id);

        if constexpr (std::is_same_v<T, hir::StmtId>) {
          return analyze_statement(id);

        } else if constexpr (std::is_same_v<T, hir::ExprId>) {
          return analyze_expression(id);
        }

        return {};
      },
      item.value);
}

FlowResult FlowAnalyzer::analyze_statement(hir::StmtId id) {
  if (!id.is_valid()) return {};

  return std::visit(
      [this](auto &node) -> FlowResult {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::ReturnStatement>) {
          return {.falls_through = false, .returns = true};

        } else if constexpr (std::is_same_v<T, hir::BreakStatement>) {
          return {.falls_through = false, .breaks = true};

        } else if constexpr (std::is_same_v<T, hir::ContinueStatement>) {
          return {.falls_through = false, .continues = true};

        } else if constexpr (std::is_same_v<T, hir::ExpressionStatement>) {
          return analyze_expression(node.expression);
        }

        return {};
      },
      hir_.statements.get(id));
}

FlowResult FlowAnalyzer::analyze_block(hir::BlockExpression &node) {
  FlowResult flow;

  for (const auto &item : node.items) {
    SourceSlice slice = get_item_slice(item);

    if (!flow.falls_through) {
      diagnostics::report_unreachable_code(context, slice);
      continue;
    }

    append(flow, analyze_item(item));
  }

  if (node.value.is_valid()) {
    SourceSlice slice = get_expression_slice(node.value);

    if (!flow.falls_through) {
      diagnostics::report_unreachable_code(context, slice);
    } else {
      append(flow, analyze_expression(node.value));
    }
  }

  return flow;
}

FlowResult FlowAnalyzer::analyze_expression(hir::ExprId id) {
  if (!id.is_valid()) return {};

  auto &expression = hir_.expressions.get(id);

  if (auto *conditional = std::get_if<hir::IfExpression>(&expression)) {
    FlowResult then_flow = analyze_expression(conditional->then_branch);

    FlowResult else_flow = conditional->else_branch.is_valid() ? analyze_expression(conditional->else_branch) : FlowResult{};

    FlowResult result{.falls_through = then_flow.falls_through || else_flow.falls_through, .returns = then_flow.returns || else_flow.returns, .diverges = then_flow.diverges || else_flow.diverges,
                          .breaks = then_flow.breaks || else_flow.breaks,
                          .continues = then_flow.continues || else_flow.continues};

    if (!conditional->else_branch.is_valid() && result.falls_through) {
      result.missing_return_slice = conditional->keyword_slice;

    } else if (then_flow.falls_through) {
      result.missing_return_slice = has_slice(then_flow.missing_return_slice) ? then_flow.missing_return_slice : get_expression_slice(conditional->then_branch);

    } else if (else_flow.falls_through) {
      result.missing_return_slice = has_slice(else_flow.missing_return_slice) ? else_flow.missing_return_slice : get_expression_slice(conditional->else_branch);
    }

    return result;
  }

  if (auto *loop = std::get_if<hir::WhileExpression>(&expression)) {
    FlowResult body = analyze_expression(loop->body);

    auto *condition = std::get_if<hir::BooleanLiteral>(&hir_.expressions.get(loop->condition));

    // A constant-false loop never executes its body.
    if (condition && !condition->value) return {};

    // Break exits this loop. Continue and ordinary fallthrough start another
    // iteration; neither escapes the loop.
    if (condition && condition->value) {
      const bool loops_again = body.falls_through || body.continues;
      return {
          .falls_through = body.breaks,
          .returns = body.returns,
          .diverges = body.diverges || loops_again,
      };
    }

    // With an unknown condition, the loop may execute zero times. Its own
    // break/continue effects are consumed here and do not escape outward.
    return {
        .falls_through = true,
        .returns = body.returns,
        .diverges = body.diverges,
    };
  }

  if (auto *block = std::get_if<hir::BlockExpression>(&expression)) {
    return analyze_block(*block);
  }

  if (auto *match = std::get_if<hir::MatchExpression>(&expression)) {
    FlowResult result{.falls_through = false};
    bool has_irrefutable_arm = false;
    std::vector<SymbolId> covered_variants;

    for (const auto &arm : match->arms) {
      const auto &pattern = hir_.patterns.get(arm.pattern);
      if (has_irrefutable_arm) continue;

      if (std::holds_alternative<hir::NamedPattern>(pattern) ||
          std::holds_alternative<hir::WildcardPattern>(pattern)) {
        has_irrefutable_arm = true;
      } else if (const auto *variant =
                     std::get_if<hir::EnumVariantPattern>(&pattern)) {
        const bool covers_variant =
            std::all_of(variant->arguments.begin(), variant->arguments.end(),
                        [this](hir::PatternId argument) {
                          const auto &payload = hir_.patterns.get(argument);
                          return std::holds_alternative<hir::NamedPattern>(payload) ||
                                 std::holds_alternative<hir::WildcardPattern>(payload);
                        });
        if (covers_variant) {
          if (std::find(covered_variants.begin(), covered_variants.end(),
                        variant->symbol) != covered_variants.end())
            continue;
          covered_variants.push_back(variant->symbol);
        }
      }

      const FlowResult arm_flow = analyze_expression(arm.body);
      result.falls_through |= arm_flow.falls_through;
      result.returns |= arm_flow.returns;
      result.diverges |= arm_flow.diverges;
      result.breaks |= arm_flow.breaks;
      result.continues |= arm_flow.continues;
    }

    // The TypeChecker guarantees exhaustiveness. Only reachable arms
    // contribute to the resulting control flow.
    return result;
  }

  TypeId type = std::visit([](const auto &node) { return node.type; }, expression);

  if (type.is_valid() && context.get_env().types.get(type).kind == TypeKind::Never) { return {.falls_through = false, .returns = false, .diverges = true}; }

  return {};
}

} // namespace celestia::semantic