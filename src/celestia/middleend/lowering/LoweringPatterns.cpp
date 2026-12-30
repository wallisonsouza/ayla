#include "celestia/middleend/lowering/Lowering.hpp"

#include <type_traits>
#include <variant>

namespace celestia::lowering {

void Lowering::bind_pattern(hir::PatternId id, ir::ValueId value) {
  if (!id.is_valid() || !value.is_valid()) return;

  const auto &pattern = context_.hir.patterns.get(id);
  std::visit(
      [this, value](const auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          if (node.symbol.is_valid()) context_.values[node.symbol] = value;
        } else if constexpr (std::is_same_v<T, hir::WildcardPattern>) {
          // A wildcard intentionally does not bind the incoming value.
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          // Variant tests and payload extraction belong to match lowering.
        }
      },
      pattern);
}



bool Lowering::lower_pattern_test(hir::PatternId id, ir::ValueId value,
                                    ir::BlockId success, ir::BlockId failure) {
  if (!id.is_valid() || !value.is_valid() || !success.is_valid() ||
      !failure.is_valid() || !context_.block.is_valid())
    return false;

  const auto &pattern = context_.hir.patterns.get(id);
  return std::visit([&](const auto &node) -> bool {
    using T = std::decay_t<decltype(node)>;
    if constexpr (std::is_same_v<T, hir::NamedPattern>)
      return lower_named_pattern(node, value, success);
    else if constexpr (std::is_same_v<T, hir::WildcardPattern>)
      return lower_wildcard_pattern(success);
    else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>)
      return lower_enum_pattern_test(node, value, success, failure);
    else
      return false;
  }, pattern);
}

bool Lowering::lower_pattern_bind(hir::PatternId id, ir::ValueId value,
                                  ir::BlockId success) {
  if (!id.is_valid() || !value.is_valid() || !success.is_valid() ||
      !context_.block.is_valid())
    return false;

  const auto &pattern = context_.hir.patterns.get(id);
  return std::visit([&](const auto &node) -> bool {
    using T = std::decay_t<decltype(node)>;
    if constexpr (std::is_same_v<T, hir::NamedPattern>)
      return lower_named_pattern(node, value, success);
    else if constexpr (std::is_same_v<T, hir::WildcardPattern>)
      return lower_wildcard_pattern(success);
    else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>)
      return lower_enum_pattern_bind(node, value, success);
    else
      return false;
  }, pattern);
}

bool Lowering::lower_named_pattern(const hir::NamedPattern &pattern,
                                   ir::ValueId value, ir::BlockId success) {
  if (!value.is_valid() || !success.is_valid() || !context_.block.is_valid())
    return false;
  if (pattern.symbol.is_valid()) context_.values[pattern.symbol] = value;
  context_.ir.append_instruction(context_.block, ir::InstructionKind::Branch,
      ir::ValueId::invalid(), {}, {}, ir::FunctionId::invalid(),
      ir::ModuleId::invalid(), success);
  return true;
}

bool Lowering::lower_wildcard_pattern(ir::BlockId success) {
  if (!success.is_valid() || !context_.block.is_valid()) return false;
  context_.ir.append_instruction(context_.block, ir::InstructionKind::Branch,
      ir::ValueId::invalid(), {}, {}, ir::FunctionId::invalid(),
      ir::ModuleId::invalid(), success);
  return true;
}

bool Lowering::lower_enum_pattern_test(const hir::EnumVariantPattern &pattern,
                                       ir::ValueId value, ir::BlockId success,
                                       ir::BlockId failure) {
  if (!value.is_valid() || !success.is_valid() || !failure.is_valid() ||
      !context_.block.is_valid())
    return false;

  const auto *enumeration =
      semantic::get_type_definition<semantic::EnumType>(
          context_.compiler.environment().types, pattern.type);
  if (!enumeration) return false;

  size_t variant_index = 0;
  bool variant_found = false;
  for (; variant_index < enumeration->variants.size(); ++variant_index) {
    const auto &candidate = enumeration->variants[variant_index];
    if ((pattern.symbol.is_valid() && candidate.symbol == pattern.symbol) ||
        (!pattern.symbol.is_valid() && !pattern.path.empty() &&
         candidate.name == pattern.path.last().text)) {
      variant_found = true;
      break;
    }
  }
  if (!variant_found ||
      enumeration->variants[variant_index].payload.size() != pattern.arguments.size())
    return false;

  const auto tag = lower_enum_tag(value);
  if (!tag.is_valid()) return false;

  const auto tag_type = context_.ir.get_module().values.get(tag).type;
  const auto expected_tag = context_.ir.create_value(tag_type);
  if (!expected_tag.is_valid()) return false;
  emit(ir::InstructionKind::Constant, expected_tag, {},
       static_cast<int64_t>(variant_index));

  const auto bool_type =
      context_.ir.get_global().create_primitive_type(ir::TypeKind::Bool);
  const auto condition = context_.ir.create_value(bool_type);
  if (!condition.is_valid()) return false;
  emit(ir::InstructionKind::Equal, condition, {tag, expected_tag});

  const auto variant_block = context_.ir.create_block(context_.function);
  if (!variant_block.is_valid()) return false;
  context_.ir.append_instruction(context_.block,
      ir::InstructionKind::ConditionalBranch, ir::ValueId::invalid(),
      {condition}, {}, ir::FunctionId::invalid(), ir::ModuleId::invalid(),
      variant_block, failure);
  context_.block = variant_block;

  for (size_t i = 0; i < pattern.arguments.size(); ++i) {
    const auto argument = pattern.arguments[i];
    if (!argument.is_valid()) return false;
    const auto &argument_node = context_.hir.patterns.get(argument);
    if (std::holds_alternative<hir::WildcardPattern>(argument_node)) continue;

    const auto payload_type = std::visit(
        [](const auto &node) -> semantic::TypeId {
          if constexpr (requires { node.type; }) return node.type;
          return semantic::TypeId::invalid();
        }, argument_node);
    if (!payload_type.is_valid()) return false;

    const auto payload =
        lower_enum_payload(value, tag, static_cast<int64_t>(i), payload_type);
    if (!payload.is_valid()) return false;

    const auto next = context_.ir.create_block(context_.function);
    if (!next.is_valid() ||
        !lower_pattern_test(argument, payload, next, failure))
      return false;
    context_.block = next;
  }

  context_.ir.append_instruction(context_.block, ir::InstructionKind::Branch,
      ir::ValueId::invalid(), {}, {}, ir::FunctionId::invalid(),
      ir::ModuleId::invalid(), success);
  return true;
}

bool Lowering::lower_enum_pattern_bind(const hir::EnumVariantPattern &pattern,
                                       ir::ValueId value,
                                       ir::BlockId success) {
  if (!value.is_valid() || !success.is_valid() || !context_.block.is_valid())
    return false;

  const auto *enumeration =
      semantic::get_type_definition<semantic::EnumType>(
          context_.compiler.environment().types, pattern.type);
  if (!enumeration) return false;

  size_t variant_index = 0;
  bool variant_found = false;
  for (; variant_index < enumeration->variants.size(); ++variant_index) {
    const auto &candidate = enumeration->variants[variant_index];
    if ((pattern.symbol.is_valid() && candidate.symbol == pattern.symbol) ||
        (!pattern.symbol.is_valid() && !pattern.path.empty() &&
         candidate.name == pattern.path.last().text)) {
      variant_found = true;
      break;
    }
  }
  if (!variant_found ||
      enumeration->variants[variant_index].payload.size() != pattern.arguments.size())
    return false;

  ir::ValueId tag = ir::ValueId::invalid();
  if (!pattern.arguments.empty()) {
    tag = lower_enum_tag(value);
    if (!tag.is_valid()) return false;
  }

  for (size_t i = 0; i < pattern.arguments.size(); ++i) {
    const auto argument = pattern.arguments[i];
    if (!argument.is_valid()) return false;
    const auto &argument_node = context_.hir.patterns.get(argument);
    if (std::holds_alternative<hir::WildcardPattern>(argument_node)) continue;

    const auto payload_type = std::visit(
        [](const auto &node) -> semantic::TypeId {
          if constexpr (requires { node.type; }) return node.type;
          return semantic::TypeId::invalid();
        }, argument_node);
    if (!payload_type.is_valid()) return false;

    const auto payload =
        lower_enum_payload(value, tag, static_cast<int64_t>(i), payload_type);
    if (!payload.is_valid()) return false;

    const auto next = context_.ir.create_block(context_.function);
    if (!next.is_valid() || !lower_pattern_bind(argument, payload, next))
      return false;
    context_.block = next;
  }

  context_.ir.append_instruction(context_.block, ir::InstructionKind::Branch,
      ir::ValueId::invalid(), {}, {}, ir::FunctionId::invalid(),
      ir::ModuleId::invalid(), success);
  return true;
}

} // namespace celestia::lowering
