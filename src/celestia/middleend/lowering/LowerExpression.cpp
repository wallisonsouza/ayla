#include "celestia/middleend/lowering/Lowering.hpp"
#include <type_traits>

namespace celestia::lowering {
ir::ValueId Lowering::lower_expression(hir::ExprId id) {
  if (!id.is_valid()) return ir::ValueId::invalid();
  const auto &expression = context_.hir.expressions.get(id);
  return std::visit(
      [&](const auto &node) -> ir::ValueId {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::NumberLiteral>)
          return lower_number(node);
        else if constexpr (std::is_same_v<T, hir::StringLiteral>)
          return lower_string(node);
        else if constexpr (std::is_same_v<T, hir::BooleanLiteral>)
          return lower_boolean(node);
        else if constexpr (std::is_same_v<T, hir::IdentifierExpression>)
          return lower_identifier(node);
        else if constexpr (std::is_same_v<T, hir::BinaryExpression>)
          return lower_binary(node);
        else if constexpr (std::is_same_v<T, hir::CallExpression>)
          return lower_call(node);
        else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
          lower_block(node);
          return ir::ValueId::invalid();
        } else
          return ir::ValueId::invalid();
      },
      expression);
}

ir::ValueId Lowering::lower_identifier(const hir::IdentifierExpression &node) {
  auto it = context_.values.find(node.symbol);
  return it == context_.values.end() ? ir::ValueId::invalid() : it->second;
}

ir::ValueId Lowering::lower_call(const hir::CallExpression &node) {
  const auto function = context_.functions.find(node.symbol);
  if (function == context_.functions.end() || !function->second.is_valid())
    return ir::ValueId::invalid();

  std::vector<ir::ValueId> arguments;
  arguments.reserve(node.arguments.size());
  for (const auto argument : node.arguments) {
    const auto value = lower_expression(argument);
    if (!value.is_valid()) return ir::ValueId::invalid();
    arguments.push_back(value);
  }

  const auto result_type = lower_type(node.type);
  if (!result_type.is_valid()) return ir::ValueId::invalid();

  const auto result = context_.ir.create_value(result_type);
  if (!result.is_valid()) return ir::ValueId::invalid();

  emit(ir::InstructionKind::Call, result, std::move(arguments), {}, function->second);
  return result;
}

ir::ValueId Lowering::lower_binary(const hir::BinaryExpression &node) {
  auto lhs = lower_expression(node.lhs);
  auto rhs = lower_expression(node.rhs);
  if (!lhs.is_valid() || !rhs.is_valid()) return ir::ValueId::invalid();
  ir::InstructionKind kind;
  switch (node.operation) {
  case BinaryOperation::Add: kind = ir::InstructionKind::Add; break;
  case BinaryOperation::Subtract: kind = ir::InstructionKind::Sub; break;
  case BinaryOperation::Multiply: kind = ir::InstructionKind::Mul; break;
  case BinaryOperation::Divide: kind = ir::InstructionKind::Div; break;
  case BinaryOperation::Modulo: kind = ir::InstructionKind::Mod; break;
  case BinaryOperation::And: kind = ir::InstructionKind::And; break;
  case BinaryOperation::Or: kind = ir::InstructionKind::Or; break;
  case BinaryOperation::Equal: kind = ir::InstructionKind::Equal; break;
  case BinaryOperation::NotEqual: kind = ir::InstructionKind::NotEqual; break;
  case BinaryOperation::Less: kind = ir::InstructionKind::Less; break;
  case BinaryOperation::LessEqual: kind = ir::InstructionKind::LessEqual; break;
  case BinaryOperation::Greater: kind = ir::InstructionKind::Greater; break;
  case BinaryOperation::GreaterEqual: kind = ir::InstructionKind::GreaterEqual; break;
  case BinaryOperation::Assign: return rhs;
  }
  auto type = lower_type(node.type);
  if (!type.is_valid()) return ir::ValueId::invalid();
  auto result = context_.ir.create_value(type);
  emit(kind, result, {lhs, rhs});
  return result;
}
} // namespace celestia::lowering