#include "celestia/middleend/ir/verifier/IRVerifier.hpp"

#include <cstdint>
#include <sstream>
#include <unordered_set>
#include <vector>

#include "celestia/middleend/ir/Type.hpp"

namespace celestia::ir {
namespace {

bool is_terminator(InstructionKind kind) { return kind == InstructionKind::Return || kind == InstructionKind::Branch || kind == InstructionKind::ConditionalBranch || kind == InstructionKind::Unreachable; }

struct FunctionVerifier {
  const IRProgram &program;
  const IRModule &module;
  const Function &function;
  std::vector<std::string> &errors;
  std::unordered_set<uint32_t> defined_values;
  std::unordered_set<uint32_t> owned_blocks;

  std::string location() const {
    std::ostringstream out;
    out << "module " << module.id.index() << ", function @" << function.name.index();
    return out.str();
  }

  void error(const std::string &message) const { errors.push_back(location() + ": " + message); }

  bool valid_type(TypeId id) const { return id.is_valid() && id.index() < program.get_global().type_count(); }

  bool valid_value(ValueId id) const { return id.is_valid() && id.index() < module.values.size(); }

  bool valid_block(BlockId id) const { return id.is_valid() && id.index() < module.blocks.size() && owned_blocks.contains(id.index()); }

  TypeKind value_type(ValueId id) const {
    if (!valid_value(id) || !valid_type(module.values.get(id).type)) return TypeKind::Void;
    return program.get_global().get_type(module.values.get(id).type).kind;
  }

  void define_value(ValueId id, const std::string &where) {
    if (!valid_value(id)) {
      error(where + " references an invalid result value");
      return;
    }
    if (!defined_values.insert(id.index()).second) error(where + " defines value %" + std::to_string(id.index()) + " more than once");
  }

  void verify_instruction(const Instruction &instruction, BlockId block_id, bool is_last) {
    const auto where = "block bb" + std::to_string(block_id.index()) + ", instruction " + std::to_string(instruction.id.index());

    for (const auto operand : instruction.operands) {
      if (!valid_value(operand)) {
        error(where + " uses an invalid value");
      } else if (!defined_values.contains(operand.index())) {
        error(where + " uses value %" + std::to_string(operand.index()) + " before it is defined or outside this function");
      }
    }

    if (is_terminator(instruction.kind) && !is_last) error(where + " is a terminator but is not the final instruction in its block");

    switch (instruction.kind) {
    case InstructionKind::Constant: {
      if (!instruction.result.is_valid()) {
        error(where + " constant has no result");
        break;
      }
      const auto kind = value_type(instruction.result);
      bool compatible = false;
      if (std::holds_alternative<bool>(instruction.data))
        compatible = kind == TypeKind::Bool;
      else if (std::holds_alternative<char>(instruction.data))
        compatible = kind == TypeKind::Char;
      else if (std::holds_alternative<int64_t>(instruction.data))
        compatible = kind == TypeKind::Int || kind == TypeKind::Int8 || kind == TypeKind::Int16 || kind == TypeKind::Int32 || kind == TypeKind::Int64;
      else if (std::holds_alternative<uint64_t>(instruction.data))
        compatible = kind == TypeKind::UInt || kind == TypeKind::UInt8 || kind == TypeKind::UInt16 || kind == TypeKind::UInt32 || kind == TypeKind::UInt64;
      else if (std::holds_alternative<float>(instruction.data))
        compatible = kind == TypeKind::F32;
      else if (std::holds_alternative<double>(instruction.data))
        compatible = kind == TypeKind::F32 || kind == TypeKind::F64;
      else if (std::holds_alternative<std::string>(instruction.data))
        compatible = kind == TypeKind::String;
      if (!compatible) error(where + " constant payload does not match its result type");
      break;
    }

    case InstructionKind::Add:
    case InstructionKind::Sub:
    case InstructionKind::Mul:
    case InstructionKind::Div:
    case InstructionKind::Mod:
    case InstructionKind::And:
    case InstructionKind::Or:
    case InstructionKind::Equal:
    case InstructionKind::NotEqual:
    case InstructionKind::Less:
    case InstructionKind::LessEqual:
    case InstructionKind::Greater:
    case InstructionKind::GreaterEqual: {
      if (instruction.operands.size() != 2 || !valid_value(instruction.result)) {
        error(where + " binary instruction requires two operands and a result");
        break;
      }
      if (!valid_value(instruction.operands[0]) || !valid_value(instruction.operands[1])) break;
      const auto lhs = module.values.get(instruction.operands[0]).type;
      const auto rhs = module.values.get(instruction.operands[1]).type;
      const auto result = module.values.get(instruction.result).type;
      if (!valid_type(lhs) || !valid_type(rhs) || !valid_type(result)) {
        error(where + " binary instruction references an invalid type");
        break;
      }
      if (lhs != rhs) error(where + " binary operands have different types");
      const bool comparison = instruction.kind == InstructionKind::Equal || instruction.kind == InstructionKind::NotEqual || instruction.kind == InstructionKind::Less ||
                              instruction.kind == InstructionKind::LessEqual || instruction.kind == InstructionKind::Greater || instruction.kind == InstructionKind::GreaterEqual;
      if (comparison) {
        if (program.get_global().get_type(result).kind != TypeKind::Bool) error(where + " comparison result must be bool");
      } else if (instruction.kind == InstructionKind::And || instruction.kind == InstructionKind::Or) {
        if (program.get_global().get_type(lhs).kind != TypeKind::Bool || program.get_global().get_type(result).kind != TypeKind::Bool) error(where + " logical operands and result must be bool");
      } else if (lhs != result) {
        error(where + " arithmetic result type differs from operand type");
      }
      break;
    }

    case InstructionKind::Negate:
    case InstructionKind::Not: {
      if (instruction.operands.size() != 1 || !valid_value(instruction.result)) {
        error(where + " unary instruction requires one operand and a result");
        break;
      }
      if (!valid_value(instruction.operands[0])) break;
      const auto operand_type = module.values.get(instruction.operands[0]).type;
      const auto result_type = module.values.get(instruction.result).type;
      if (!valid_type(operand_type) || !valid_type(result_type)) {
        error(where + " unary instruction references an invalid type");
        break;
      }
      if (operand_type != result_type) error(where + " unary operand and result types differ");
      if (instruction.kind == InstructionKind::Not && program.get_global().get_type(operand_type).kind != TypeKind::Bool) error(where + " logical not operand must be bool");
      break;
    }

    case InstructionKind::Call: {
      if (!instruction.callee_module.is_valid() || instruction.callee_module.index() >= program.module_count()) {
        error(where + " call references an invalid callee module");
        break;
      }
      const auto &callee_module = program.get_module(instruction.callee_module);
      if (!instruction.callee.is_valid() || instruction.callee.index() >= callee_module.functions.size()) {
        error(where + " call references an invalid function");
        break;
      }
      const auto &callee = callee_module.functions.get(instruction.callee);
      if (instruction.operands.size() != callee.parameters.size()) error(where + " call argument count does not match the callee signature");
      const auto count = instruction.operands.size() < callee.parameters.size() ? instruction.operands.size() : callee.parameters.size();
      for (size_t i = 0; i < count; ++i) {
        const auto argument = instruction.operands[i];
        if (valid_value(argument) && module.values.get(argument).type != callee.parameters[i].type) error(where + " argument " + std::to_string(i) + " has an incompatible type");
      }
      if (!valid_value(instruction.result)) {
        error(where + " call has no valid result value");
      } else if (valid_type(callee.return_type) && module.values.get(instruction.result).type != callee.return_type) {
        error(where + " call result type differs from the callee return type");
      }
      break;
    }

    case InstructionKind::Return: {
      if (instruction.operands.size() > 1) {
        error(where + " return accepts at most one value");
        break;
      }
      const auto return_kind = program.get_global().get_type(function.return_type).kind;
      if (instruction.operands.empty()) {
        if (return_kind != TypeKind::Void) error(where + " non-void function returns without a value");
      } else if (valid_value(instruction.operands.front())) {
        if (return_kind == TypeKind::Void)
          error(where + " void function returns a value");
        else if (module.values.get(instruction.operands.front()).type != function.return_type)
          error(where + " returned value has an incompatible type");
      }
      break;
    }

    case InstructionKind::MakeEnum: {
      if (!valid_value(instruction.result)) {
        error(where + " make_enum has no valid result");
        break;
      }
      const auto result_type = module.values.get(instruction.result).type;
      if (!valid_type(result_type) || program.get_global().get_type(result_type).kind != TypeKind::Enum) {
        error(where + " make_enum result is not an enum type");
        break;
      }
      const auto &enumeration = static_cast<const EnumType &>(program.get_global().get_type(result_type));
      const auto *variant_index = std::get_if<int64_t>(&instruction.data);
      if (!variant_index || *variant_index < 0 || static_cast<size_t>(*variant_index) >= enumeration.variants.size()) {
        error(where + " make_enum variant index is out of range");
        break;
      }
      const auto &variant = enumeration.variants[static_cast<size_t>(*variant_index)];
      if (instruction.operands.size() != variant.payload.size()) {
        error(where + " make_enum payload count does not match the variant");
        break;
      }
      for (size_t i = 0; i < instruction.operands.size(); ++i) {
        const auto operand = instruction.operands[i];
        if (valid_value(operand) && module.values.get(operand).type != variant.payload[i])
          error(where + " make_enum payload " + std::to_string(i) + " has an incompatible type");
      }
      break;
    }

    case InstructionKind::GetEnumTag: {
      if (instruction.operands.size() != 1 || !valid_value(instruction.result)) {
        error(where + " get_enum_tag requires one operand and a result");
        break;
      }
      const auto operand = instruction.operands.front();
      if (!valid_value(operand)) break;
      const auto enum_type = module.values.get(operand).type;
      const auto result_type = module.values.get(instruction.result).type;
      if (!valid_type(enum_type) || program.get_global().get_type(enum_type).kind != TypeKind::Enum) {
        error(where + " get_enum_tag operand is not an enum");
        break;
      }
      if (!valid_type(result_type) || program.get_global().get_type(result_type).kind != TypeKind::Int32)
        error(where + " get_enum_tag result must be int32");
      if (!std::holds_alternative<std::monostate>(instruction.data))
        error(where + " get_enum_tag must not have immediate data");
      break;
    }

    case InstructionKind::ExtractEnumPayload: {
      if (instruction.operands.size() != 2 || !valid_value(instruction.result)) {
        error(where + " extract_enum_payload requires an enum, its tag, and a result");
        break;
      }
      const auto enum_value = instruction.operands[0];
      const auto tag_value = instruction.operands[1];
      if (!valid_value(enum_value) || !valid_value(tag_value)) break;
      const auto enum_type = module.values.get(enum_value).type;
      const auto tag_type = module.values.get(tag_value).type;
      const auto result_type = module.values.get(instruction.result).type;
      if (!valid_type(enum_type) || program.get_global().get_type(enum_type).kind != TypeKind::Enum) {
        error(where + " extract_enum_payload first operand is not an enum");
        break;
      }
      if (!valid_type(tag_type) || program.get_global().get_type(tag_type).kind != TypeKind::Int32)
        error(where + " extract_enum_payload tag must be int32");
      const auto *payload_index = std::get_if<int64_t>(&instruction.data);
      if (!payload_index || *payload_index < 0) {
        error(where + " extract_enum_payload has an invalid payload index");
        break;
      }
      if (!valid_type(result_type)) {
        error(where + " extract_enum_payload result has an invalid type");
        break;
      }
      const auto &enumeration = static_cast<const EnumType &>(program.get_global().get_type(enum_type));
      bool compatible = false;
      for (const auto &variant : enumeration.variants) {
        const auto index = static_cast<size_t>(*payload_index);
        if (index < variant.payload.size() && variant.payload[index] == result_type) {
          compatible = true;
          break;
        }
      }
      if (!compatible)
        error(where + " extract_enum_payload index or result type does not match any enum variant payload");
      break;
    }

    case InstructionKind::MakeStruct: {
      if (!valid_value(instruction.result)) {
        error(where + " make_struct has no valid result");
        break;
      }
      const auto result_type = module.values.get(instruction.result).type;
      if (!valid_type(result_type) || program.get_global().get_type(result_type).kind != TypeKind::Struct) {
        error(where + " make_struct result is not a struct type");
        break;
      }
      const auto &type = static_cast<const StructType &>(program.get_global().get_type(result_type));
      if (!type.module.is_valid() || type.module.index() >= program.module_count() || type.id.index() >= program.get_module(type.module).structs.size()) {
        error(where + " make_struct references an invalid struct declaration");
        break;
      }
      const auto &structure = program.get_module(type.module).structs.get(type.id);
      if (instruction.operands.size() != structure.fields.size()) error(where + " make_struct field count does not match the struct");
      const auto count = instruction.operands.size() < structure.fields.size() ? instruction.operands.size() : structure.fields.size();
      for (size_t i = 0; i < count; ++i) {
        if (valid_value(instruction.operands[i]) && module.values.get(instruction.operands[i]).type != structure.fields[i].type)
          error(where + " struct field " + std::to_string(i) + " has an incompatible type");
      }
      break;
    }

    case InstructionKind::ExtractField: {
      if (instruction.operands.size() != 1 || !valid_value(instruction.result)) {
        error(where + " extract_field requires one operand and a result");
        break;
      }
      if (!valid_value(instruction.operands.front())) break;
      const auto base_type = module.values.get(instruction.operands.front()).type;
      if (!valid_type(base_type) || program.get_global().get_type(base_type).kind != TypeKind::Struct) {
        error(where + " extract_field operand is not a struct");
        break;
      }
      const auto &type = static_cast<const StructType &>(program.get_global().get_type(base_type));
      if (!type.module.is_valid() || type.module.index() >= program.module_count() || type.id.index() >= program.get_module(type.module).structs.size()) {
        error(where + " extract_field references an invalid struct declaration");
        break;
      }
      const auto *index = std::get_if<int64_t>(&instruction.data);
      const auto &fields = program.get_module(type.module).structs.get(type.id).fields;
      if (!index || *index < 0 || static_cast<size_t>(*index) >= fields.size()) {
        error(where + " extract_field index is out of range");
      } else if (module.values.get(instruction.result).type != fields[static_cast<size_t>(*index)].type) {
        error(where + " extract_field result type does not match the selected field");
      }
      break;
    }

    case InstructionKind::StoreField: {
      if (instruction.operands.size() != 2 || instruction.result.is_valid()) {
        error(where + " store_field requires a base and value, and no result");
        break;
      }
      if (!valid_value(instruction.operands[0]) || !valid_value(instruction.operands[1])) break;
      const auto base_type = module.values.get(instruction.operands[0]).type;
      if (!valid_type(base_type) || program.get_global().get_type(base_type).kind != TypeKind::Struct) {
        error(where + " store_field base is not a struct");
        break;
      }
      const auto &type = static_cast<const StructType &>(program.get_global().get_type(base_type));
      if (!type.module.is_valid() || type.module.index() >= program.module_count() || type.id.index() >= program.get_module(type.module).structs.size()) {
        error(where + " store_field references an invalid struct declaration");
        break;
      }
      const auto *index = std::get_if<int64_t>(&instruction.data);
      const auto &fields = program.get_module(type.module).structs.get(type.id).fields;
      if (!index || *index < 0 || static_cast<size_t>(*index) >= fields.size())
        error(where + " store_field index is out of range");
      else if (module.values.get(instruction.operands[1]).type != fields[static_cast<size_t>(*index)].type)
        error(where + " store_field value type does not match the selected field");
      break;
    }

    case InstructionKind::Unreachable:
      if (instruction.result.is_valid()) error(where + " unreachable must not define a result");
      if (!instruction.operands.empty()) error(where + " unreachable must not have operands");
      if (!std::holds_alternative<std::monostate>(instruction.data)) error(where + " unreachable must not have immediate data");
      break;

    case InstructionKind::Branch:
      if (!instruction.operands.empty()) error(where + " branch must not have operands");
      if (!valid_block(instruction.true_target)) error(where + " branch target is not in this function");
      break;

    case InstructionKind::ConditionalBranch:
      if (instruction.operands.size() != 1) {
        error(where + " conditional branch requires one condition");
      } else if (valid_value(instruction.operands.front()) && value_type(instruction.operands.front()) != TypeKind::Bool) {
        error(where + " conditional branch condition must be bool");
      }
      if (!valid_block(instruction.true_target) || !valid_block(instruction.false_target)) error(where + " conditional branch target is not in this function");
      break;

    case InstructionKind::Phi:
      if (!valid_value(instruction.result) || instruction.operands.size() != 2) error(where + " phi requires a result and exactly two incoming values");
      if (!valid_block(instruction.true_target) || !valid_block(instruction.false_target)) error(where + " phi predecessor is not in this function");
      if (valid_value(instruction.result) && instruction.operands.size() == 2) {
        for (const auto operand : instruction.operands) {
          if (valid_value(operand) && module.values.get(operand).type != module.values.get(instruction.result).type) error(where + " phi incoming value has an incompatible type");
        }
      }
      break;

    case InstructionKind::MakeInterface:
    case InstructionKind::InterfaceCall:
      // These instructions are not currently emitted by Lowering. Their
      // interface-specific checks can be added when their representation is used.
      break;
    }
  }

  void run() {
    if (!valid_type(function.return_type)) {
      error("function has an invalid return type");
      return;
    }

    for (const auto &parameter : function.parameters) {
      if (!valid_value(parameter.value)) {
        error("function parameter references an invalid value");
        continue;
      }
      if (!valid_type(parameter.type)) {
        error("function parameter has an invalid type");
        continue;
      }
      if (module.values.get(parameter.value).type != parameter.type) error("function parameter type differs from its value type");
      define_value(parameter.value, "function parameter");
    }

    for (const auto block_id : function.blocks) {
      if (!block_id.is_valid() || block_id.index() >= module.blocks.size()) {
        error("function contains an invalid basic block reference");
        continue;
      }
      if (!owned_blocks.insert(block_id.index()).second) error("function contains a duplicate basic block reference");
    }

    if (function.blocks.empty()) return;
    if (!valid_block(function.entry)) error("entry block is not part of the function");

    // Collect every definition first. Block storage order is not execution
    // order, and values produced in predecessor blocks may feed later blocks
    // or Phi nodes.
    for (const auto block_id : function.blocks) {
      if (!valid_block(block_id)) continue;
      const auto &block = module.blocks.get(block_id);
      for (const auto instruction_id : block.instructions) {
        if (!instruction_id.is_valid() || instruction_id.index() >= module.instructions.size()) continue;
        const auto &instruction = module.instructions.get(instruction_id);
        if (instruction.result.is_valid()) define_value(instruction.result, "instruction " + std::to_string(instruction_id.index()));
      }
    }

    for (const auto block_id : function.blocks) {
      if (!valid_block(block_id)) continue;
      const auto &block = module.blocks.get(block_id);
      if (block.id != block_id) error("basic block ID does not match its table index");
      if (block.instructions.empty()) {
        error("basic block bb" + std::to_string(block_id.index()) + " has no terminator");
        continue;
      }

      for (size_t i = 0; i < block.instructions.size(); ++i) {
        const auto instruction_id = block.instructions[i];
        if (!instruction_id.is_valid() || instruction_id.index() >= module.instructions.size()) {
          error("basic block bb" + std::to_string(block_id.index()) + " references an invalid instruction");
          continue;
        }
        const auto &instruction = module.instructions.get(instruction_id);
        if (instruction.id != instruction_id) error("instruction ID does not match its table index");
        verify_instruction(instruction, block_id, i + 1 == block.instructions.size());
      }

      if (!block.instructions.empty()) {
        const auto last_id = block.instructions.back();
        if (last_id.is_valid() && last_id.index() < module.instructions.size() && !is_terminator(module.instructions.get(last_id).kind))
          error("basic block bb" + std::to_string(block_id.index()) + " has no terminator");
      }
    }

    for (size_t i = 0; i < module.values.size(); ++i) {
      const auto &value = module.values.get(ValueId{static_cast<uint32_t>(i)});
      if (value.id.index() != i) error("value ID does not match its table index");
      if (!valid_type(value.type)) {
        error("value %" + std::to_string(i) + " has an invalid type");
      } else if (!defined_values.contains(static_cast<uint32_t>(i))) {
        // Values belong to one function. Values defined in another function
        // are checked by that function's verifier instance.
        bool belongs_to_another_function = false;
        for (const auto &candidate : module.functions) {
          if (candidate.id == function.id) continue;
          for (const auto &parameter : candidate.parameters) belongs_to_another_function |= parameter.value.index() == i;
          for (const auto candidate_block : candidate.blocks) {
            if (!candidate_block.is_valid() || candidate_block.index() >= module.blocks.size()) continue;
            for (const auto candidate_instruction : module.blocks.get(candidate_block).instructions) {
              if (candidate_instruction.is_valid() && candidate_instruction.index() < module.instructions.size())
                belongs_to_another_function |= module.instructions.get(candidate_instruction).result.index() == i;
            }
          }
        }
        if (!belongs_to_another_function) error("value %" + std::to_string(i) + " has no definition");
      }
    }
  }
};

} // namespace

std::vector<std::string> IRVerifier::verify() const {
  std::vector<std::string> errors;
  const auto &modules = program_.get_modules();

  for (size_t type_index = 0; type_index < program_.get_global().type_count(); ++type_index) {
    const auto &type = program_.get_global().get_type(TypeId{static_cast<uint32_t>(type_index)});
    if (type.kind == TypeKind::Enum) {
      const auto &enumeration = static_cast<const EnumType &>(type);
      for (const auto &variant : enumeration.variants) {
        for (const auto payload_type : variant.payload) {
          if (!payload_type.is_valid() || payload_type.index() >= program_.get_global().type_count())
            errors.push_back("enum " + program_.get_global().get_string(enumeration.name) + " has a variant with an invalid payload type");
        }
      }
    }
  }

  for (size_t module_index = 0; module_index < modules.size(); ++module_index) {
    if (!modules[module_index]) {
      errors.push_back("program contains a null module");
      continue;
    }
    const auto &module = *modules[module_index];
    if (module.id.index() != module_index) errors.push_back("module ID does not match its program index");

    for (const auto imported : module.imports) {
      if (!imported.is_valid() || imported.index() >= modules.size()) errors.push_back("module " + std::to_string(module_index) + " imports an invalid module");
    }

    for (size_t i = 0; i < module.structs.size(); ++i) {
      const auto &structure = module.structs.get(StructId{static_cast<uint32_t>(i)});
      if (structure.id.index() != i) errors.push_back("module " + std::to_string(module_index) + " has a struct ID mismatch");
      for (const auto &field : structure.fields) {
        if (!field.type.is_valid() || field.type.index() >= program_.get_global().type_count()) errors.push_back("module " + std::to_string(module_index) + " struct field has an invalid type");
      }
    }

    for (size_t i = 0; i < module.functions.size(); ++i) {
      const auto &function = module.functions.get(FunctionId{static_cast<uint32_t>(i)});
      if (function.id.index() != i) errors.push_back("module " + std::to_string(module_index) + " has a function ID mismatch");
      FunctionVerifier{program_, module, function, errors}.run();
    }
  }

  return errors;
}

} // namespace celestia::ir
