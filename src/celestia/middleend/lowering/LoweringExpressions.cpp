#include "celestia/middleend/lowering/Lowering.hpp"
#include "celestia/middleend/lowering/TypeUtil.hpp"
#include <algorithm>
#include <stdexcept>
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
        else if constexpr (std::is_same_v<T, hir::StructLiteral>)
          return lower_struct_literal(node);
        else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>)
          return lower_member_access(node);
        else if constexpr (std::is_same_v<T, hir::IfExpression>)
          return lower_if(node);
        else if constexpr (std::is_same_v<T, hir::MatchExpression>)
          return lower_match(node);
        else if constexpr (std::is_same_v<T, hir::BlockExpression>)
          return lower_block(node);
        else
          return ir::ValueId::invalid();
      },
      expression);
}

ir::ValueId Lowering::lower_identifier(const hir::IdentifierExpression &node) {
  auto it = context_.values.find(node.symbol);
  return it == context_.values.end() ? ir::ValueId::invalid() : it->second;
}

ir::ValueId Lowering::lower_call(const hir::CallExpression &node) {
  // Enum constructors are represented as calls in HIR but do not refer to
  // FunctionDeclarations. Their callee is a MemberAccess on an enum type.
  if (!node.symbol.is_valid()) {
    const auto *member = std::get_if<hir::MemberAccessExpression>(&context_.hir.expressions.get(node.callee));
    if (!member) return ir::ValueId::invalid();

    const auto *enumeration = semantic::get_type_definition<semantic::EnumType>(context_.compiler.environment().types, node.type);

    if (!enumeration) return ir::ValueId::invalid();
    const auto *variant = enumeration->get_variant(member->member.text);
    if (!variant || variant->payload.size() != node.arguments.size()) return ir::ValueId::invalid();

    const auto result_type = lower_type(node.type);
    if (!result_type.is_valid()) return ir::ValueId::invalid();
    const auto &ir_enum = static_cast<const ir::EnumType &>(context_.ir.get_global().get_type(result_type));

    size_t variant_index = 0;
    for (; variant_index < enumeration->variants.size(); ++variant_index)
      if (enumeration->variants[variant_index].name == variant->name) break;
    if (variant_index >= ir_enum.variants.size()) return ir::ValueId::invalid();

    std::vector<ir::ValueId> payload;
    payload.reserve(node.arguments.size());
    for (const auto argument : node.arguments) {
      const auto value = lower_expression(argument);
      if (!value.is_valid()) return ir::ValueId::invalid();
      payload.push_back(value);
    }

    const auto result = context_.ir.create_value(result_type);
    if (!result.is_valid()) return ir::ValueId::invalid();
    emit(ir::InstructionKind::MakeEnum, result, std::move(payload), static_cast<int64_t>(variant_index));
    return result;
  }

  const auto function = context_.compiler.find_ir_function(node.symbol);
  if (!function.module.is_valid() || !function.function.is_valid()) return ir::ValueId::invalid();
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
  emit(ir::InstructionKind::Call, result, std::move(arguments), {}, function.function, function.module);
  return result;
}

ir::ValueId Lowering::lower_struct_literal(const hir::StructLiteral &node) {

  const auto *semantic_struct = semantic::get_type_definition<semantic::StructType>(context_.compiler.environment().types, node.type);

  if (!semantic_struct) return ir::ValueId::invalid();

  const auto type = lower_type(node.type);
  if (!type.is_valid()) return ir::ValueId::invalid();

  const auto &ir_type = context_.ir.get_global().get_type(type);
  if (ir_type.kind != ir::TypeKind::Struct) return ir::ValueId::invalid();

  const auto &struct_type = static_cast<const ir::StructType &>(ir_type);
  ir::IRContext structure_context(context_.ir.get_program(), struct_type.module);
  const auto &structure = structure_context.get_struct(struct_type.id);

  std::vector<ir::ValueId> operands(structure.fields.size(), ir::ValueId::invalid());

  for (const auto &field : node.fields) {
    if (!semantic_struct->has_member(field.name.text)) return ir::ValueId::invalid();

    const auto found =
        std::find_if(structure.fields.begin(), structure.fields.end(), [&](const ir::StructField &candidate) { return context_.ir.get_global().get_string(candidate.name) == field.name.text; });

    if (found == structure.fields.end()) return ir::ValueId::invalid();

    const size_t index = static_cast<size_t>(std::distance(structure.fields.begin(), found));
    if (operands[index].is_valid()) return ir::ValueId::invalid();

    operands[index] = lower_expression(field.value);
    if (!operands[index].is_valid()) return ir::ValueId::invalid();
  }

  for (const auto value : operands)
    if (!value.is_valid()) return ir::ValueId::invalid();

  const auto result = context_.ir.create_value(type);
  if (!result.is_valid()) return ir::ValueId::invalid();

  emit(ir::InstructionKind::MakeStruct, result, std::move(operands));
  return result;
}

ir::ValueId Lowering::lower_member_access(const hir::MemberAccessExpression &node) {
  const auto base = context_.hir.expressions.get(node.base);
  const auto base_type = std::visit([](const auto &expression) { return expression.type; }, base);

  const auto lowered_type = lower_type(base_type);
  if (!lowered_type.is_valid()) return ir::ValueId::invalid();

  const auto &ir_type = context_.ir.get_global().get_type(lowered_type);

  if (ir_type.kind == ir::TypeKind::Enum) return lower_enum_variant_access(node, lowered_type);

  if (ir_type.kind == ir::TypeKind::Struct) return lower_struct_field_access(node, lowered_type);

  return ir::ValueId::invalid();
}

ir::ValueId Lowering::lower_enum_variant_access(const hir::MemberAccessExpression &node, ir::TypeId lowered_type) {
  const auto base = context_.hir.expressions.get(node.base);
  const auto base_type = std::visit([](const auto &expression) { return expression.type; }, base);

  const auto *enumeration = semantic::get_type_definition<semantic::EnumType>(context_.compiler.environment().types, base_type);

  if (!enumeration) return ir::ValueId::invalid();

  const auto *variant = enumeration->get_variant(node.member.text);
  if (!variant || !variant->payload.empty()) return ir::ValueId::invalid();

  size_t variant_index = 0;
  for (; variant_index < enumeration->variants.size(); ++variant_index)
    if (enumeration->variants[variant_index].name == variant->name) break;

  const auto &ir_enum = static_cast<const ir::EnumType &>(context_.ir.get_global().get_type(lowered_type));

  if (variant_index >= ir_enum.variants.size()) return ir::ValueId::invalid();

  const auto result_type = lower_type(node.type);
  if (!result_type.is_valid()) return ir::ValueId::invalid();

  const auto result = context_.ir.create_value(result_type);
  if (!result.is_valid()) return ir::ValueId::invalid();

  emit(ir::InstructionKind::MakeEnum, result, {}, static_cast<int64_t>(variant_index));
  return result;
}

ir::ValueId Lowering::lower_struct_field_access(const hir::MemberAccessExpression &node, ir::TypeId lowered_type) {
  const auto base = context_.hir.expressions.get(node.base);
  const auto base_type = std::visit([](const auto &expression) { return expression.type; }, base);

  const auto *semantic_struct = semantic::get_type_definition<semantic::StructType>(context_.compiler.environment().types, base_type);

  if (!semantic_struct || !semantic_struct->has_member(node.member.text)) return ir::ValueId::invalid();

  const auto &struct_type = static_cast<const ir::StructType &>(context_.ir.get_global().get_type(lowered_type));

  ir::IRContext structure_context(context_.ir.get_program(), struct_type.module);
  const auto &structure = structure_context.get_struct(struct_type.id);

  const auto found = std::find_if(structure.fields.begin(), structure.fields.end(), [&](const ir::StructField &field) { return context_.ir.get_global().get_string(field.name) == node.member.text; });

  if (found == structure.fields.end()) return ir::ValueId::invalid();

  const auto base_value = lower_expression(node.base);
  if (!base_value.is_valid()) return ir::ValueId::invalid();

  const auto result_type = lower_type(node.type);
  if (!result_type.is_valid()) return ir::ValueId::invalid();

  const auto result = context_.ir.create_value(result_type);
  if (!result.is_valid()) return ir::ValueId::invalid();

  const auto index = static_cast<int64_t>(std::distance(structure.fields.begin(), found));

  emit(ir::InstructionKind::ExtractField, result, {base_value}, index);
  return result;
}

ir::ValueId Lowering::lower_enum_tag(ir::ValueId value) {
  if (!value.is_valid()) return ir::ValueId::invalid();
  const auto enum_type = context_.ir.get_module().values.get(value).type;
  if (!enum_type.is_valid() || context_.ir.get_global().get_type(enum_type).kind != ir::TypeKind::Enum) return ir::ValueId::invalid();

  const auto tag_type = context_.ir.get_global().create_primitive_type(ir::TypeKind::Int32);
  const auto result = context_.ir.create_value(tag_type);
  if (!result.is_valid()) return ir::ValueId::invalid();
  emit(ir::InstructionKind::GetEnumTag, result, {value});
  return result;
}

ir::ValueId Lowering::lower_enum_payload(ir::ValueId value, ir::ValueId tag, int64_t payload_index, semantic::TypeId payload_type) {
  if (!value.is_valid() || !tag.is_valid() || payload_index < 0) return ir::ValueId::invalid();

  const auto enum_type = context_.ir.get_module().values.get(value).type;
  const auto tag_type = context_.ir.get_module().values.get(tag).type;
  if (!enum_type.is_valid() || context_.ir.get_global().get_type(enum_type).kind != ir::TypeKind::Enum || !tag_type.is_valid() ||
      context_.ir.get_global().get_type(tag_type).kind != ir::TypeKind::Int32)
    return ir::ValueId::invalid();

  const auto result_type = lower_type(payload_type);
  if (!result_type.is_valid()) return ir::ValueId::invalid();
  const auto result = context_.ir.create_value(result_type);
  if (!result.is_valid()) return ir::ValueId::invalid();
  emit(ir::InstructionKind::ExtractEnumPayload, result, {value, tag}, payload_index);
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

ir::ValueId Lowering::lower_if(const hir::IfExpression &node) {
  const auto condition = lower_expression(node.condition);
  if (!condition.is_valid()) return ir::ValueId::invalid();

  const auto then_block = context_.ir.create_block(context_.function);
  const auto else_block = context_.ir.create_block(context_.function);
  if (!then_block.is_valid() || !else_block.is_valid()) return ir::ValueId::invalid();

  context_.ir.append_instruction(context_.block, ir::InstructionKind::ConditionalBranch, ir::ValueId::invalid(), {condition}, {}, ir::FunctionId::invalid(), ir::ModuleId::invalid(), then_block,
                                 else_block);

  context_.block = then_block;
  const auto then_value = lower_expression(node.then_branch);
  const auto then_end = context_.block;
  const bool then_terminated = block_terminated(then_end);

  context_.block = else_block;
  const auto else_value = node.else_branch.is_valid() ? lower_expression(node.else_branch) : ir::ValueId::invalid();
  const auto else_end = context_.block;
  const bool else_terminated = block_terminated(else_end);

  // Both branches terminate: the if-expression has no continuation.
  if (then_terminated && else_terminated) {
    context_.block = else_end;
    return ir::ValueId::invalid();
  }

  const auto merge_block = context_.ir.create_block(context_.function);
  if (!merge_block.is_valid()) return ir::ValueId::invalid();

  if (!then_terminated) { context_.ir.append_instruction(then_end, ir::InstructionKind::Branch, ir::ValueId::invalid(), {}, {}, ir::FunctionId::invalid(), ir::ModuleId::invalid(), merge_block); }

  if (!else_terminated) { context_.ir.append_instruction(else_end, ir::InstructionKind::Branch, ir::ValueId::invalid(), {}, {}, ir::FunctionId::invalid(), ir::ModuleId::invalid(), merge_block); }

  context_.block = merge_block;

  // A value-producing if needs a phi when both control-flow paths reach
  // the merge. If one path returns, the surviving path already determines
  // the expression value.
  if (then_terminated) return else_value;
  if (else_terminated) return then_value;
  if (!then_value.is_valid() || !else_value.is_valid()) return ir::ValueId::invalid();

  const auto result_type = lower_type(node.type);
  if (!result_type.is_valid()) return ir::ValueId::invalid();

  const auto result = context_.ir.create_value(result_type);
  if (!result.is_valid()) return ir::ValueId::invalid();

  context_.ir.append_instruction(context_.block, ir::InstructionKind::Phi, result, {then_value, else_value}, {}, ir::FunctionId::invalid(), ir::ModuleId::invalid(), then_end, else_end);
  return result;
}

ir::ValueId Lowering::lower_match(const hir::MatchExpression &node) {
  if (!node.value.is_valid() || node.arms.empty()) return ir::ValueId::invalid();

  const auto scrutinee = lower_expression(node.value);
  if (!scrutinee.is_valid()) return ir::ValueId::invalid();

  const auto append_branch = [&](ir::BlockId from, ir::BlockId to) {
    return context_.ir.append_instruction(from, ir::InstructionKind::Branch,
                                          ir::ValueId::invalid(), {}, {},
                                          ir::FunctionId::invalid(),
                                          ir::ModuleId::invalid(), to);
  };

  const auto pattern_type = [&](hir::PatternId id) -> semantic::TypeId {
    if (!id.is_valid()) return semantic::TypeId::invalid();
    return std::visit(
        [](const auto &pattern) -> semantic::TypeId {
          if constexpr (requires { pattern.type; }) return pattern.type;
          return semantic::TypeId::invalid();
        },
        context_.hir.patterns.get(id));
  };

  const auto variant_index = [&](const hir::EnumVariantPattern &pattern) -> size_t {
    const auto *enumeration =
        semantic::get_type_definition<semantic::EnumType>(
            context_.compiler.environment().types, pattern.type);
    if (!enumeration) return static_cast<size_t>(-1);

    for (size_t i = 0; i < enumeration->variants.size(); ++i) {
      const auto &variant = enumeration->variants[i];
      if (pattern.symbol.is_valid() && variant.symbol == pattern.symbol)
        return i;
      if (!pattern.symbol.is_valid() && !pattern.path.empty() &&
          variant.name == pattern.path.last().text)
        return i;
    }
    return static_cast<size_t>(-1);
  };

  // Emits a test for a pattern and branches to success/failure. Bindings are
  // created only on the path where all tests in the pattern have succeeded.
  auto emit_pattern_test = [&](auto &&self, hir::PatternId id, ir::ValueId value,
                               ir::BlockId success, ir::BlockId failure) -> bool {
    if (!id.is_valid() || !value.is_valid() || !context_.block.is_valid())
      return false;

    const auto &pattern = context_.hir.patterns.get(id);
    if (const auto *named = std::get_if<hir::NamedPattern>(&pattern)) {
      if (named->symbol.is_valid()) context_.values[named->symbol] = value;
      append_branch(context_.block, success);
      return true;
    }
    if (std::holds_alternative<hir::WildcardPattern>(pattern)) {
      append_branch(context_.block, success);
      return true;
    }

    const auto *enumeration_pattern =
        std::get_if<hir::EnumVariantPattern>(&pattern);
    if (!enumeration_pattern) return false;

    const size_t index = variant_index(*enumeration_pattern);
    if (index == static_cast<size_t>(-1)) return false;

    const auto tag = lower_enum_tag(value);
    if (!tag.is_valid()) return false;

    const auto tag_type = context_.ir.get_module().values.get(tag).type;
    const auto expected_tag = context_.ir.create_value(tag_type);
    if (!expected_tag.is_valid()) return false;
    emit(ir::InstructionKind::Constant, expected_tag, {},
         static_cast<int64_t>(index));

    const auto bool_type =
        context_.ir.get_global().create_primitive_type(ir::TypeKind::Bool);
    const auto condition = context_.ir.create_value(bool_type);
    if (!condition.is_valid()) return false;
    emit(ir::InstructionKind::Equal, condition, {tag, expected_tag});

    const auto variant_block = context_.ir.create_block(context_.function);
    if (!variant_block.is_valid()) return false;
    context_.ir.append_instruction(
        context_.block, ir::InstructionKind::ConditionalBranch,
        ir::ValueId::invalid(), {condition}, {}, ir::FunctionId::invalid(),
        ir::ModuleId::invalid(), variant_block, failure);
    context_.block = variant_block;

    for (size_t i = 0; i < enumeration_pattern->arguments.size(); ++i) {
      const auto argument_pattern = enumeration_pattern->arguments[i];
      if (std::holds_alternative<hir::WildcardPattern>(
              context_.hir.patterns.get(argument_pattern)))
        continue;

      const auto payload_type = pattern_type(argument_pattern);
      if (!payload_type.is_valid()) return false;
      const auto payload =
          lower_enum_payload(value, tag, static_cast<int64_t>(i), payload_type);
      if (!payload.is_valid()) return false;

      const auto next = context_.ir.create_block(context_.function);
      if (!next.is_valid()) return false;
      if (!self(self, argument_pattern, payload, next, failure)) return false;
      context_.block = next;
    }

    append_branch(context_.block, success);
    return true;
  };

  // Used for the final arm, which is the exhaustive fallback after the
  // preceding arms have failed. It extracts and binds payloads without
  // repeating a tag test.
  auto bind_pattern_values = [&](auto &&self, hir::PatternId id,
                                 ir::ValueId value) -> bool {
    if (!id.is_valid() || !value.is_valid()) return false;
    const auto &pattern = context_.hir.patterns.get(id);

    if (const auto *named = std::get_if<hir::NamedPattern>(&pattern)) {
      if (named->symbol.is_valid()) context_.values[named->symbol] = value;
      return true;
    }
    if (std::holds_alternative<hir::WildcardPattern>(pattern)) return true;

    const auto *enumeration_pattern =
        std::get_if<hir::EnumVariantPattern>(&pattern);
    if (!enumeration_pattern) return false;

    // A variant without payload has nothing to bind. Its tag was already
    // established by the preceding pattern tests, so extracting it again
    // would only emit an unused GetEnumTag instruction.
    if (enumeration_pattern->arguments.empty()) return true;

    const auto tag = lower_enum_tag(value);
    if (!tag.is_valid()) return false;
    for (size_t i = 0; i < enumeration_pattern->arguments.size(); ++i) {
      const auto argument_pattern = enumeration_pattern->arguments[i];
      if (std::holds_alternative<hir::WildcardPattern>(
              context_.hir.patterns.get(argument_pattern)))
        continue;

      const auto payload_type = pattern_type(argument_pattern);
      if (!payload_type.is_valid()) return false;
      const auto payload =
          lower_enum_payload(value, tag, static_cast<int64_t>(i), payload_type);
      if (!payload.is_valid() ||
          !self(self, argument_pattern, payload))
        return false;
    }
    return true;
  };

  struct Incoming {
    ir::BlockId block;
    ir::ValueId value;
  };
  std::vector<Incoming> incoming;
  incoming.reserve(node.arms.size());

  for (size_t i = 0; i < node.arms.size(); ++i) {
    const auto &arm = node.arms[i];

    // Pattern bindings are local to this arm. Pattern testing may assign
    // bindings before a later nested test fails, so preserve the incoming
    // environment and restore it after lowering the arm body.
    const auto outer_values = context_.values;

    const auto arm_block = context_.ir.create_block(context_.function);
    if (!arm_block.is_valid()) return ir::ValueId::invalid();

    ir::BlockId next_arm = ir::BlockId::invalid();
    if (i + 1 < node.arms.size()) {
      next_arm = context_.ir.create_block(context_.function);
      if (!next_arm.is_valid()) return ir::ValueId::invalid();
      if (!emit_pattern_test(emit_pattern_test, arm.pattern, scrutinee,
                             arm_block, next_arm))
        return ir::ValueId::invalid();
      context_.block = arm_block;
    } else {
      // Exhaustiveness is checked by the TypeChecker. The last arm is the
      // fallback for all values not handled by previous arms.
      if (!bind_pattern_values(bind_pattern_values, arm.pattern, scrutinee))
        return ir::ValueId::invalid();
      append_branch(context_.block, arm_block);
      context_.block = arm_block;
    }

    const auto value = lower_expression(arm.body);
    const auto end_block = context_.block;
    if (!block_terminated(end_block))
      incoming.push_back({.block = end_block, .value = value});

    // Do not let symbols introduced by this arm (including bindings from
    // partially tested nested patterns) become visible in later arms.
    context_.values = outer_values;

    if (next_arm.is_valid()) context_.block = next_arm;
  }

  if (incoming.empty()) return ir::ValueId::invalid();
  if (incoming.size() == 1) {
    context_.block = incoming.front().block;
    return incoming.front().value;
  }

  const auto result_type = lower_type(node.type);
  if (!result_type.is_valid()) return ir::ValueId::invalid();
  const bool produces_value =
      context_.ir.get_global().get_type(result_type).kind != ir::TypeKind::Void;

  auto merged_block = incoming.front().block;
  auto merged_value = incoming.front().value;

  for (size_t i = 1; i < incoming.size(); ++i) {
    const auto join = context_.ir.create_block(context_.function);
    if (!join.is_valid()) return ir::ValueId::invalid();

    append_branch(merged_block, join);
    append_branch(incoming[i].block, join);

    if (produces_value) {
      if (!merged_value.is_valid() || !incoming[i].value.is_valid())
        return ir::ValueId::invalid();
      const auto phi = context_.ir.create_value(result_type);
      if (!phi.is_valid()) return ir::ValueId::invalid();
      context_.ir.append_instruction(
          join, ir::InstructionKind::Phi, phi,
          {merged_value, incoming[i].value}, {}, ir::FunctionId::invalid(),
          ir::ModuleId::invalid(), merged_block, incoming[i].block);
      merged_value = phi;
    } else {
      merged_value = ir::ValueId::invalid();
    }

    merged_block = join;
  }

  context_.block = merged_block;
  return merged_value;
}

ir::ValueId Lowering::lower_number(const hir::NumberLiteral &node) {
  auto type = lower_type(node.type);
  if (!type.is_valid()) return ir::ValueId::invalid();
  const auto &semantic_type = context_.compiler.environment().types.get(node.type);
  if (semantic_type.kind == semantic::TypeKind::Primitive) {
    const auto primitive = static_cast<const semantic::PrimitiveType &>(semantic_type).primitive;
    if (primitive == semantic::PrimitiveKind::F32 || primitive == semantic::PrimitiveKind::F64) {
      auto value = context_.ir.create_value(type);
      emit(ir::InstructionKind::Constant, value, {}, std::stod(node.value));
      return value;
    }
  }
  auto value = context_.ir.create_value(type);
  emit(ir::InstructionKind::Constant, value, {}, static_cast<int64_t>(std::stoll(node.value, nullptr, 0)));
  return value;
}

ir::ValueId Lowering::lower_string(const hir::StringLiteral &node) {
  auto type = lower_type(node.type);
  if (!type.is_valid()) return ir::ValueId::invalid();
  auto value = context_.ir.create_value(type);
  emit(ir::InstructionKind::Constant, value, {}, node.value);
  return value;
}

ir::ValueId Lowering::lower_boolean(const hir::BooleanLiteral &node) {
  auto type = lower_type(node.type);
  if (!type.is_valid()) return ir::ValueId::invalid();
  auto value = context_.ir.create_value(type);
  emit(ir::InstructionKind::Constant, value, {}, node.value);
  return value;
}

} // namespace celestia::lowering
