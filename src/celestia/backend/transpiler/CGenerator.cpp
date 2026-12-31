#include "CGenerator.hpp"
#include "CAST.hpp"

#include "celestia/middleend/ir/IRGlobal.hpp"
#include "celestia/middleend/ir/Instruction.hpp"
#include "celestia/middleend/ir/Type.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <unordered_set>

namespace celestia::codegen {
namespace {

std::string escape_c_string(std::string_view value) {
  std::ostringstream result;
  for (unsigned char c : value) {
    switch (c) {
    case '\\': result << "\\\\"; break;
    case '"': result << "\\\""; break;
    case '\n': result << "\n"; break;
    case '\r': result << "\\r"; break;
    case '\t': result << "\\t"; break;
    default:
      if (c < 0x20 || c >= 0x7f)
        result << "\\x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(c) << std::dec;
      else
        result << static_cast<char>(c);
    }
  }
  return result.str();
}

} // namespace

std::string CGenerator::identifier(std::string_view name) const {
  std::string result;
  result.reserve(name.size() + 1);
  for (unsigned char c : name)
    result.push_back(std::isalnum(c) || c == '_' ? static_cast<char>(c) : '_');
  if (result.empty() || std::isdigit(static_cast<unsigned char>(result.front())))
    result.insert(result.begin(), '_');
  return result;
}

std::string CGenerator::struct_name(ir::ModuleId module, ir::StructId structure) const {
  const auto &m = program.get_module(module);
  const auto &s = m.structs.get(structure);
  return "ayla_m" + std::to_string(module.index()) + "_" +
         identifier(program.get_global().get_string(s.name));
}

std::string CGenerator::enum_name(ir::ModuleId module, ir::StringId name) const {
  return "ayla_enum_m" + std::to_string(module.index()) + "_" +
         identifier(program.get_global().get_string(name));
}

std::string CGenerator::function_name(ir::ModuleId module, ir::StringId name) const {
  return "ayla_m" + std::to_string(module.index()) + "_" +
         identifier(program.get_global().get_string(name));
}

std::string CGenerator::value_name(ir::ValueId value) const {
  return "_v" + std::to_string(value.index());
}

std::string CGenerator::type_name(ir::TypeId id) const {
  if (!id.is_valid()) return "void";
  const auto &type = program.get_global().get_type(id);
  switch (type.kind) {
  case ir::TypeKind::Void: return "void";
  case ir::TypeKind::Bool: return "bool";
  case ir::TypeKind::Char: return "char";
  case ir::TypeKind::Int: return "int64_t";
  case ir::TypeKind::UInt: return "uint64_t";
  case ir::TypeKind::Int8: return "int8_t";
  case ir::TypeKind::Int16: return "int16_t";
  case ir::TypeKind::Int32: return "int32_t";
  case ir::TypeKind::Int64: return "int64_t";
  case ir::TypeKind::UInt8: return "uint8_t";
  case ir::TypeKind::UInt16: return "uint16_t";
  case ir::TypeKind::UInt32: return "uint32_t";
  case ir::TypeKind::UInt64: return "uint64_t";
  case ir::TypeKind::F32: return "float";
  case ir::TypeKind::F64: return "double";
  case ir::TypeKind::String: return "const char *";
  case ir::TypeKind::Pointer: {
    const auto &pointer = static_cast<const ir::PointerType &>(type);
    return type_name(pointer.pointee) + " *";
  }
  case ir::TypeKind::Array: {
    const auto &array = static_cast<const ir::ArrayType &>(type);
    return type_name(array.element_type) + " *";
  }
  case ir::TypeKind::Struct: {
    const auto &structure = static_cast<const ir::StructType &>(type);
    return struct_name(structure.module, structure.id);
  }
  case ir::TypeKind::Enum: {
    const auto &enumeration = static_cast<const ir::EnumType &>(type);
    return enum_name(enumeration.module, enumeration.name);
  }
  case ir::TypeKind::Interface: return "void *";
  case ir::TypeKind::Function: return "void *";
  }
  return "void";
}

void CGenerator::collect_type(ir::TypeId id, std::unordered_set<ir::TypeId> &seen,
                              std::vector<ir::TypeId> &ordered) {
  if (!id.is_valid() || !seen.insert(id).second) return;
  ordered.push_back(id);
  const auto &type = program.get_global().get_type(id);
  if (type.kind == ir::TypeKind::Pointer)
    collect_type(static_cast<const ir::PointerType &>(type).pointee, seen, ordered);
  else if (type.kind == ir::TypeKind::Array)
    collect_type(static_cast<const ir::ArrayType &>(type).element_type, seen, ordered);
  else if (type.kind == ir::TypeKind::Function) {
    const auto &function = static_cast<const ir::FunctionType &>(type);
    for (auto parameter : function.parameters) collect_type(parameter, seen, ordered);
    collect_type(function.return_type, seen, ordered);
  } else if (type.kind == ir::TypeKind::Struct) {
    const auto &structure_type = static_cast<const ir::StructType &>(type);
    const auto &structure = program.get_module(structure_type.module).structs.get(structure_type.id);
    for (const auto &field : structure.fields) collect_type(field.type, seen, ordered);
  } else if (type.kind == ir::TypeKind::Enum) {
    const auto &enumeration = static_cast<const ir::EnumType &>(type);
    for (const auto &variant : enumeration.variants)
      for (auto payload_type : variant.payload) collect_type(payload_type, seen, ordered);
  }
}

void CGenerator::generate_type_declarations(const std::vector<ir::TypeId> &types) {
  // Forward declarations allow cross-module and mutually-referential types.
  std::unordered_set<std::string> forward_declared;
  for (const auto &module_ptr : program.get_modules()) {
    if (!module_ptr) continue;
    for (const auto &structure : module_ptr->structs) {
      const auto name = struct_name(module_ptr->id, structure.id);
      if (forward_declared.insert(name).second)
        out << "typedef struct " << name << " " << name << ";\n";
    }
  }
  for (auto id : types) {
    const auto &type = program.get_global().get_type(id);
    if (type.kind == ir::TypeKind::Enum) {
      const auto &enumeration = static_cast<const ir::EnumType &>(type);
      const auto name = enum_name(enumeration.module, enumeration.name);
      if (forward_declared.insert(name).second)
        out << "typedef struct " << name << " " << name << ";\n";
    }
  }
  out << "\n";

  c::TranslationUnit declarations;
  std::unordered_set<std::string> emitted;
  for (const auto &module_ptr : program.get_modules()) {
    if (!module_ptr) continue;
    for (const auto &structure : module_ptr->structs) {
      const auto name = struct_name(module_ptr->id, structure.id);
      if (!emitted.insert(name).second) continue;
      c::StructDeclaration declaration;
      declaration.name = name;
      for (const auto &field : structure.fields)
        declaration.fields.push_back({type_name(field.type),
          identifier(program.get_global().get_string(field.name))});
      declarations.structures.push_back(std::move(declaration));
    }
  }
  c::Emitter(out).emit(declarations);
  emitted.clear();
  for (auto id : types) {
    const auto &type = program.get_global().get_type(id);
    if (type.kind == ir::TypeKind::Enum) {
      const auto &enumeration = static_cast<const ir::EnumType &>(type);
      const auto name = enum_name(enumeration.module, enumeration.name);
      if (emitted.insert(name).second) generate_enum(enumeration);
    }
  }
  out << "\n";
}

void CGenerator::generate_struct(ir::ModuleId module, const ir::Struct &structure) {
  const auto name = struct_name(module, structure.id);
  out << "struct " << name << " {\n";
  if (structure.fields.empty()) out << "  uint8_t _empty;\n";
  for (const auto &field : structure.fields)
    out << "  " << type_name(field.type) << " " << identifier(program.get_global().get_string(field.name)) << ";\n";
  out << "};\n\n";
}

void CGenerator::generate_enum(const ir::EnumType &enumeration) {
  const auto name = enum_name(enumeration.module, enumeration.name);
  out << "struct " << name << " {\n  int32_t tag;\n";
  const bool has_payload = std::any_of(enumeration.variants.begin(), enumeration.variants.end(),
                                       [](const ir::EnumVariant &variant) { return !variant.payload.empty(); });
  if (has_payload) {
    out << "  union {\n";
    for (std::size_t i = 0; i < enumeration.variants.size(); ++i) {
      const auto &variant = enumeration.variants[i];
      if (variant.payload.empty()) continue;
      out << "    struct { ";
      for (std::size_t j = 0; j < variant.payload.size(); ++j)
        out << type_name(variant.payload[j]) << " _" << j << "; ";
      out << "} v" << i << ";\n";
    }
    out << "  } payload;\n";
  }
  out << "};\n\n";
}

void CGenerator::generate() {
  out << "/* Generated by Ayla. Do not edit. */\n"
         "#include <stdbool.h>\n#include <stdint.h>\n#include <stddef.h>\n\n";

  std::unordered_set<ir::TypeId> seen;
  std::vector<ir::TypeId> types;
  for (const auto &module_ptr : program.get_modules()) {
    if (!module_ptr) continue;
    const auto &module = *module_ptr;
    for (const auto &structure : module.structs)
      for (const auto &field : structure.fields) collect_type(field.type, seen, types);
    for (const auto &function : module.functions) {
      collect_type(function.return_type, seen, types);
      for (const auto &parameter : function.parameters) collect_type(parameter.type, seen, types);
    }
    for (const auto &value : module.values) collect_type(value.type, seen, types);
  }

  generate_type_declarations(types);

  // Build typed C function declarations before emitting any function body.
  c::TranslationUnit prototypes;
  for (const auto &module_ptr : program.get_modules()) {
    if (!module_ptr) continue;
    for (const auto &function : module_ptr->functions) {
      c::FunctionDeclaration declaration;
      declaration.return_type = type_name(function.return_type);
      declaration.name = function_name(module_ptr->id, function.name);
      for (std::size_t i = 0; i < function.parameters.size(); ++i)
        declaration.parameters.push_back({type_name(function.parameters[i].type),
                                          "_arg" + std::to_string(i)});
      prototypes.prototypes.push_back(std::move(declaration));
    }
  }
  c::Emitter(out).emit(prototypes);

  for (const auto &module_ptr : program.get_modules()) {
    if (!module_ptr) continue;
    for (const auto &function : module_ptr->functions)
      generate_function(module_ptr->id, function);
  }

  // Expose the Ayla main function as the C process entry point.
  for (const auto &module_ptr : program.get_modules()) {
    if (!module_ptr) continue;
    for (const auto &function : module_ptr->functions) {
      if (!function.name.is_valid() || program.get_global().get_string(function.name) != "main" ||
          !function.parameters.empty()) continue;

      const auto &return_type = program.get_global().get_type(function.return_type);
      const auto c_name = function_name(module_ptr->id, function.name);
      if (return_type.kind == ir::TypeKind::Void) {
        out << "int main(void) { " << c_name << "(); return 0; }\n";
      } else if (return_type.kind == ir::TypeKind::Int || return_type.kind == ir::TypeKind::Int32 ||
                 return_type.kind == ir::TypeKind::Int64) {
        out << "int main(void) { return (int)" << c_name << "(); }\n";
      }
      return;
    }
  }
}

void CGenerator::generate_function_declaration(ir::ModuleId module, const ir::Function &function) {
  out << type_name(function.return_type) << " " << function_name(module, function.name) << "(";
  if (function.parameters.empty()) {
    out << "void";
  } else {
    for (std::size_t i = 0; i < function.parameters.size(); ++i) {
      if (i) out << ", ";
      out << type_name(function.parameters[i].type) << " _arg" << i;
    }
  }
  out << ")";
}

void CGenerator::generate_function(ir::ModuleId module_id, const ir::Function &function) {
  const auto &module = program.get_module(module_id);
  generate_function_declaration(module_id, function);
  out << " {\n";

  std::unordered_set<ir::ValueId> declared;
  for (const auto &parameter : function.parameters) {
    if (parameter.value.is_valid() && declared.insert(parameter.value).second)
      out << "  " << type_name(parameter.type) << " " << value_name(parameter.value) << ";\n";
  }
  for (auto block_id : function.blocks) {
    if (!block_id.is_valid()) continue;
    const auto &block = module.blocks.get(block_id);
    for (auto instruction_id : block.instructions) {
      if (!instruction_id.is_valid()) continue;
      const auto &instruction = module.instructions.get(instruction_id);
      if (instruction.result.is_valid()) {
        const auto type = module.values.get(instruction.result).type;
        if (program.get_global().get_type(type).kind != ir::TypeKind::Void &&
            declared.insert(instruction.result).second)
          out << "  " << type_name(type) << " " << value_name(instruction.result) << ";\n";
      }
    }
  }
  out << "  int32_t _ayla_pred = -1;\n";
  for (std::size_t i = 0; i < function.parameters.size(); ++i)
    out << "  " << value_name(function.parameters[i].value) << " = _arg" << i << ";\n";
  if (function.entry.is_valid()) out << "  goto bb" << function.entry.index() << ";\n";

  for (auto block_id : function.blocks) {
    if (!block_id.is_valid()) continue;
    const auto &block = module.blocks.get(block_id);
    current_block_ = block.id;
    out << "bb" << block.id.index() << ":;\n";
    for (auto instruction_id : block.instructions) {
      if (instruction_id.is_valid()) generate_instruction(module_id, module.instructions.get(instruction_id));
    }
  }
  out << "}\n\n";
}

void CGenerator::generate_enum_construction(ir::ModuleId module_id, const ir::Instruction &instruction) {
  const auto &module = program.get_module(module_id);
  const auto result_type = module.values.get(instruction.result).type;
  const auto &type = static_cast<const ir::EnumType &>(program.get_global().get_type(result_type));
  const auto index = std::get_if<int64_t>(&instruction.data);
  if (!index || *index < 0 || static_cast<std::size_t>(*index) >= type.variants.size()) {
    out << "  /* invalid enum construction */\n";
    return;
  }
  const auto variant_index = static_cast<std::size_t>(*index);
  out << "  " << value_name(instruction.result) << ".tag = " << variant_index << ";\n";
  for (std::size_t i = 0; i < instruction.operands.size(); ++i)
    out << "  " << value_name(instruction.result) << ".payload.v" << variant_index << "._" << i
        << " = " << value_name(instruction.operands[i]) << ";\n";
}

void CGenerator::generate_enum_payload_extract(ir::ModuleId module_id, const ir::Instruction &instruction) {
  const auto &module = program.get_module(module_id);
  if (instruction.operands.size() < 2) return;
  const auto enum_type_id = module.values.get(instruction.operands[0]).type;
  const auto &enumeration = static_cast<const ir::EnumType &>(program.get_global().get_type(enum_type_id));
  const auto payload_index = std::get_if<int64_t>(&instruction.data);
  if (!payload_index || *payload_index < 0) return;
  const auto result_type = module.values.get(instruction.result).type;
  out << "  switch (" << value_name(instruction.operands[1]) << ") {\n";
  for (std::size_t i = 0; i < enumeration.variants.size(); ++i) {
    const auto &variant = enumeration.variants[i];
    if (static_cast<std::size_t>(*payload_index) >= variant.payload.size() ||
        variant.payload[static_cast<std::size_t>(*payload_index)] != result_type) continue;
    out << "  case " << i << ": " << value_name(instruction.result) << " = "
        << value_name(instruction.operands[0]) << ".payload.v" << i << "._" << *payload_index << "; break;\n";
  }
  out << "  default: __builtin_unreachable();\n  }\n";
}

void CGenerator::generate_instruction(ir::ModuleId module_id, const ir::Instruction &instruction) {
  const auto &module = program.get_module(module_id);
  const auto result = instruction.result.is_valid() ? value_name(instruction.result) : std::string{};
  const auto operand = [&](std::size_t i) { return i < instruction.operands.size() ? value_name(instruction.operands[i]) : std::string("0"); };
  const auto assign = [&](const std::string &expression) {
    if (instruction.result.is_valid()) out << "  " << result << " = " << expression << ";\n";
    else out << "  " << expression << ";\n";
  };

  switch (instruction.kind) {
  case ir::InstructionKind::Constant:
    assign(std::visit([](const auto &value) -> std::string {
      using T = std::decay_t<decltype(value)>;
      if constexpr (std::is_same_v<T, std::monostate>) return "0";
      else if constexpr (std::is_same_v<T, bool>) return value ? "true" : "false";
      else if constexpr (std::is_same_v<T, char>) return "'" + std::string(1, value) + "'";
      else if constexpr (std::is_same_v<T, std::string>) return "(const char *)\"" + escape_c_string(value) + "\"";
      else return std::to_string(value);
    }, instruction.data));
    break;
  case ir::InstructionKind::Add: assign(operand(0) + " + " + operand(1)); break;
  case ir::InstructionKind::Sub: assign(operand(0) + " - " + operand(1)); break;
  case ir::InstructionKind::Mul: assign(operand(0) + " * " + operand(1)); break;
  case ir::InstructionKind::Div: assign(operand(0) + " / " + operand(1)); break;
  case ir::InstructionKind::Mod: assign(operand(0) + " % " + operand(1)); break;
  case ir::InstructionKind::And: assign(operand(0) + " && " + operand(1)); break;
  case ir::InstructionKind::Or: assign(operand(0) + " || " + operand(1)); break;
  case ir::InstructionKind::Equal: assign(operand(0) + " == " + operand(1)); break;
  case ir::InstructionKind::NotEqual: assign(operand(0) + " != " + operand(1)); break;
  case ir::InstructionKind::Less: assign(operand(0) + " < " + operand(1)); break;
  case ir::InstructionKind::LessEqual: assign(operand(0) + " <= " + operand(1)); break;
  case ir::InstructionKind::Greater: assign(operand(0) + " > " + operand(1)); break;
  case ir::InstructionKind::GreaterEqual: assign(operand(0) + " >= " + operand(1)); break;
  case ir::InstructionKind::Negate: assign("-" + operand(0)); break;
  case ir::InstructionKind::Not: assign("!" + operand(0)); break;
  case ir::InstructionKind::Call: {
    const auto callee_module = instruction.callee_module.is_valid() ? instruction.callee_module : module_id;
    const auto &callee = program.get_module(callee_module).functions.get(instruction.callee);
    std::string call = function_name(callee_module, callee.name) + "(";
    for (std::size_t i = 0; i < instruction.operands.size(); ++i) {
      if (i) call += ", ";
      call += operand(i);
    }
    call += ")";
    if (program.get_global().get_type(callee.return_type).kind == ir::TypeKind::Void)
      out << "  " << call << ";\n";
    else
      assign(call);
    break;
  }
  case ir::InstructionKind::Return:
    if (instruction.operands.empty()) out << "  return;\n";
    else out << "  return " << operand(0) << ";\n";
    break;
  case ir::InstructionKind::MakeStruct: {
    const auto &type = static_cast<const ir::StructType &>(program.get_global().get_type(module.values.get(instruction.result).type));
    const auto &structure = program.get_module(type.module).structs.get(type.id);
    std::string expression = "(" + struct_name(type.module, type.id) + "){";
    for (std::size_t i = 0; i < instruction.operands.size() && i < structure.fields.size(); ++i) {
      if (i) expression += ", ";
      expression += "." + identifier(program.get_global().get_string(structure.fields[i].name)) + " = " + operand(i);
    }
    expression += "}";
    assign(expression);
    break;
  }
  case ir::InstructionKind::StoreField: {
    if (instruction.operands.size() != 2) break;
    const auto base_type = module.values.get(instruction.operands[0]).type;
    const auto &structure_type = static_cast<const ir::StructType &>(program.get_global().get_type(base_type));
    const auto &structure = program.get_module(structure_type.module).structs.get(structure_type.id);
    const auto index = std::get_if<int64_t>(&instruction.data);
    if (index && *index >= 0 && static_cast<std::size_t>(*index) < structure.fields.size()) {
      out << "  " << operand(0) << "." << identifier(program.get_global().get_string(structure.fields[static_cast<std::size_t>(*index)].name))
          << " = " << operand(1) << ";\n";
    }
    break;
  }
  case ir::InstructionKind::ExtractField: {
    if (instruction.operands.empty()) break;
    const auto base_type = module.values.get(instruction.operands[0]).type;
    const auto &structure_type = static_cast<const ir::StructType &>(program.get_global().get_type(base_type));
    const auto &structure = program.get_module(structure_type.module).structs.get(structure_type.id);
    const auto index = std::get_if<int64_t>(&instruction.data);
    if (index && *index >= 0 && static_cast<std::size_t>(*index) < structure.fields.size())
      assign(operand(0) + "." + identifier(program.get_global().get_string(structure.fields[static_cast<std::size_t>(*index)].name)));
    break;
  }
  case ir::InstructionKind::MakeEnum:
    generate_enum_construction(module_id, instruction);
    break;
  case ir::InstructionKind::GetEnumTag:
    assign(operand(0) + ".tag");
    break;
  case ir::InstructionKind::ExtractEnumPayload:
    generate_enum_payload_extract(module_id, instruction);
    break;
  case ir::InstructionKind::Branch:
    out << "  _ayla_pred = " << (current_block_.is_valid() ? std::to_string(current_block_.index()) : "-1") << ";\n";
    if (instruction.true_target.is_valid())
      out << "  goto bb" << instruction.true_target.index() << ";\n";
    break;
  case ir::InstructionKind::ConditionalBranch:
    if (instruction.true_target.is_valid() && instruction.false_target.is_valid()) {
      out << "  if (" << operand(0) << ") { _ayla_pred = " << current_block_.index()
          << "; goto bb" << instruction.true_target.index() << "; } else { _ayla_pred = "
          << current_block_.index() << "; goto bb" << instruction.false_target.index() << "; }\n";
    }
    break;
  case ir::InstructionKind::Phi:
    out << "  if (_ayla_pred == " << instruction.true_target.index() << ") " << result << " = " << operand(0)
        << "; else " << result << " = " << operand(1) << ";\n";
    break;
  case ir::InstructionKind::Unreachable:
    out << "  __builtin_unreachable();\n";
    break;
  case ir::InstructionKind::MakeInterface:
  case ir::InstructionKind::InterfaceCall:
    out << "  /* interface dispatch is not yet supported by the C backend */\n";
    if (instruction.result.is_valid()) out << "  " << result << " = (" << type_name(module.values.get(instruction.result).type) << ")0;\n";
    break;
  }
}

} // namespace celestia::codegen
