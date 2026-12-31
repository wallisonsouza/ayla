#include "debug/ir/IRDumper.hpp"

#include <iomanip>
#include <ostream>
#include <string>
#include <type_traits>
#include <variant>

#include "celestia/middleend/ir/IRGlobal.hpp"
#include "celestia/middleend/ir/Instruction.hpp"
#include "celestia/middleend/ir/Type.hpp"
#include "celestia/middleend/ir/TypeKind.hpp"

namespace celestia::debug {

namespace {

const char *instruction_kind_name(ir::InstructionKind kind) {
  switch (kind) {
  case ir::InstructionKind::Constant: return "constant";
  case ir::InstructionKind::Add: return "add";
  case ir::InstructionKind::Sub: return "sub";
  case ir::InstructionKind::Mul: return "mul";
  case ir::InstructionKind::Div: return "div";
  case ir::InstructionKind::Mod: return "mod";
  case ir::InstructionKind::And: return "and";
  case ir::InstructionKind::Or: return "or";
  case ir::InstructionKind::Equal: return "equal";
  case ir::InstructionKind::NotEqual: return "not_equal";
  case ir::InstructionKind::Less: return "less";
  case ir::InstructionKind::LessEqual: return "less_equal";
  case ir::InstructionKind::Greater: return "greater";
  case ir::InstructionKind::GreaterEqual: return "greater_equal";
  case ir::InstructionKind::Negate: return "negate";
  case ir::InstructionKind::Not: return "not";
  case ir::InstructionKind::MakeInterface: return "make_interface";
  case ir::InstructionKind::InterfaceCall: return "interface_call";
  case ir::InstructionKind::Call: return "call";
  case ir::InstructionKind::Return: return "return";
  case ir::InstructionKind::MakeStruct: return "make_struct";
  case ir::InstructionKind::MakeEnum: return "make_enum";
  case ir::InstructionKind::GetEnumTag: return "get_enum_tag";
  case ir::InstructionKind::ExtractEnumPayload: return "extract_enum_payload";
  case ir::InstructionKind::ExtractField: return "extract_field";
  case ir::InstructionKind::StoreField: return "store_field";
  case ir::InstructionKind::Branch: return "branch";
  case ir::InstructionKind::ConditionalBranch: return "cond_branch";
  case ir::InstructionKind::Unreachable: return "unreachable";
  case ir::InstructionKind::Phi: return "phi";
  }
  return "unknown";
}

} // namespace

IRDumper::IRDumper(std::ostream &out) : out(out) {}

void IRDumper::dump(const ir::IRProgram &program) {
  const auto &modules = program.get_modules();

  out << "IRProgram";
  if (modules.empty()) {
    out << " {}\n";
    return;
  }

  out << " {\n";
  for (const auto &module : modules) {
    if (module) dump_module(program, *module);
  }
  out << "}\n";
}

void IRDumper::dump_module(const ir::IRProgram &program, const ir::IRModule &module) {
  const auto &global = program.get_global();
  const std::string name = module.name.is_valid() ? global.get_string(module.name) : "<unnamed>";

  out << "  module @" << name << " [id=" << module.id.index() << "] {\n";

  for (const auto &structure : module.structs) {
    const std::string struct_name = structure.name.is_valid() ? global.get_string(structure.name) : "<unnamed>";
    out << "    struct %" << struct_name << " {\n";
    for (const auto &field : structure.fields) {
      out << "      " << (field.name.is_valid() ? global.get_string(field.name) : "<unnamed>") << ": ";
      dump_type(global, field.type);
      out << "\n";
    }
    out << "    }\n";
  }

  for (const auto &interface : module.interfaces) {
    const std::string interface_name = interface.name.is_valid() ? global.get_string(interface.name) : "<unnamed>";
    out << "    interface %" << interface_name << " {\n";
    for (const auto &method : interface.methods) {
      out << "      " << (method.name.is_valid() ? global.get_string(method.name) : "<unnamed>") << ": ";
      dump_type(global, method.type);
      out << "\n";
    }
    out << "    }\n";
  }

  for (const auto &vtable : module.vtables) {
    out << "    vtable #" << vtable.id.index() << " interface=" << vtable.interface_id.index() << " type=" << vtable.concrete_type.index() << " [";
    for (size_t i = 0; i < vtable.methods.size(); ++i) {
      if (i) out << ", ";
      out << "@" << vtable.methods[i].index();
    }
    out << "]\n";
  }

  for (const auto &function : module.functions) {
    const std::string function_name = function.name.is_valid() ? global.get_string(function.name) : "<unnamed>";
    out << "    func @" << function_name << "(";
    for (size_t i = 0; i < function.parameters.size(); ++i) {
      if (i) out << ", ";
      const auto &parameter = function.parameters[i];
      out << (parameter.name.is_valid() ? global.get_string(parameter.name) : "<unnamed>") << ": %" << parameter.value.index() << ": ";
      dump_type(global, parameter.type);
    }
    out << ") -> ";
    dump_type(global, function.return_type);
    out << " [id=" << function.id.index() << "]";
    if (function.entry.is_valid()) out << " entry=bb" << function.entry.index();
    out << "\n";

    for (const auto block_id : function.blocks) {
      if (!block_id.is_valid()) continue;
      const auto &block = module.blocks.get(block_id);
      out << "      bb" << block.id.index() << ":\n";
      for (const auto instruction_id : block.instructions) {
        if (instruction_id.is_valid())
          dump_instruction(global, module, module.instructions.get(instruction_id));
      }
    }
  }

  if (module.values.size() != 0) {
    out << "    values {\n";
    for (const auto &value : module.values) {
      out << "      %" << value.id.index() << ": ";
      dump_type(global, value.type);
      out << "\n";
    }
    out << "    }\n";
  }

  out << "  }\n";
}

void IRDumper::dump_type(const ir::IRGlobalContext &global, ir::TypeId id) {
  if (!id.is_valid()) {
    out << "<invalid-type>";
    return;
  }

  const auto &type = global.get_type(id);
  switch (type.kind) {
  case ir::TypeKind::Array: {
    const auto &array = static_cast<const ir::ArrayType &>(type);
    out << "[";
    dump_type(global, array.element_type);
    out << "]";
    break;
  }
  case ir::TypeKind::Pointer: {
    const auto &pointer = static_cast<const ir::PointerType &>(type);
    out << "*";
    dump_type(global, pointer.pointee);
    break;
  }
  case ir::TypeKind::Function: {
    const auto &function = static_cast<const ir::FunctionType &>(type);
    out << "fn(";
    for (size_t i = 0; i < function.parameters.size(); ++i) {
      if (i) out << ", ";
      dump_type(global, function.parameters[i]);
    }
    out << ") -> ";
    dump_type(global, function.return_type);
    break;
  }
  case ir::TypeKind::Enum: {
    const auto &enumeration = static_cast<const ir::EnumType &>(type);
    out << "enum<" << enumeration.module.index() << ":" << global.get_string(enumeration.name) << ">";
    break;
  }
  case ir::TypeKind::Struct: {
    const auto &structure = static_cast<const ir::StructType &>(type);
    out << "struct<" << structure.module.index() << ":" << structure.id.index() << ">";
    break;
  }
  case ir::TypeKind::Interface: {
    const auto &interface = static_cast<const ir::InterfaceType &>(type);
    out << "interface<" << interface.module.index() << ":" << interface.id.index() << ">";
    break;
  }
  default: out << ir::type_kind_name(type.kind); break;
  }
}

void IRDumper::dump_instruction(const ir::IRGlobalContext &global, const ir::IRModule &module, const ir::Instruction &instruction) {
  out << "      ";
  if (instruction.result.is_valid())
    out << "%" << instruction.result.index() << " = ";
  else
    out << "inst#" << instruction.id.index() << " = ";
  out << instruction_kind_name(instruction.kind);
  if (instruction.kind == ir::InstructionKind::Call && instruction.callee.is_valid()) {
    if (instruction.callee_module.is_valid() && instruction.callee_module != module.id)
      out << " @" << instruction.callee_module.index() << ":" << instruction.callee.index();
    else
      out << " @" << instruction.callee.index();
  }

  for (const auto operand : instruction.operands) out << " %" << operand.index();
  if (instruction.kind == ir::InstructionKind::Branch && instruction.true_target.is_valid())
    out << " bb" << instruction.true_target.index();
  if (instruction.kind == ir::InstructionKind::ConditionalBranch) {
    out << " true=bb" << instruction.true_target.index()
        << " false=bb" << instruction.false_target.index();
  }
  if (instruction.kind == ir::InstructionKind::Phi) {
    out << " [bb" << instruction.true_target.index() << ":";
    if (!instruction.operands.empty()) out << " %" << instruction.operands[0].index();
    out << ", bb" << instruction.false_target.index() << ":";
    if (instruction.operands.size() > 1) out << " %" << instruction.operands[1].index();
    out << "]";
  }

  if (instruction.kind == ir::InstructionKind::MakeEnum) {
    if (const auto *index = std::get_if<int64_t>(&instruction.data)) {
      if (instruction.result.is_valid()) {
        const auto result_type = module.values.get(instruction.result).type;
        if (result_type.is_valid() && global.get_type(result_type).kind == ir::TypeKind::Enum) {
          const auto &enumeration = static_cast<const ir::EnumType &>(global.get_type(result_type));
          if (*index >= 0 && static_cast<size_t>(*index) < enumeration.variants.size())
            out << " variant=" << global.get_string(enumeration.variants[static_cast<size_t>(*index)].name) << "#" << *index;
          else out << " variant#" << *index;
        }
      }
    }
  }

  if (instruction.kind == ir::InstructionKind::ExtractEnumPayload) {
    if (const auto *index = std::get_if<int64_t>(&instruction.data))
      out << " payload#" << *index;
  }

  if (instruction.kind == ir::InstructionKind::ExtractField || instruction.kind == ir::InstructionKind::StoreField) {
    if (const auto *index=std::get_if<int64_t>(&instruction.data)) out << " field#" << *index;
  }

  if (instruction.kind == ir::InstructionKind::Constant) {
    out << " ";
    std::visit(
        [this](const auto &value) {
          using T = std::decay_t<decltype(value)>;
          if constexpr (std::is_same_v<T, std::monostate>)
            out << "<empty>";
          else if constexpr (std::is_same_v<T, std::string>)
            out << std::quoted(value);
          else if constexpr (std::is_same_v<T, char>)
            out << std::quoted(std::string(1, value));
          else
            out << value;
        },
        instruction.data);
  }

  if (instruction.result.is_valid()) {
    out << " : ";
    dump_type(global, module.values.get(instruction.result).type);
  }
  out << "\n";
}

} // namespace celestia::debug
