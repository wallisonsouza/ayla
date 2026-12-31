#include "CGenerator.hpp"

#include "celestia/middleend/ir/IRGlobal.hpp"
#include "celestia/middleend/ir/Instruction.hpp"
#include "celestia/middleend/ir/Type.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <type_traits>

namespace celestia::codegen {
namespace {
std::string escape_string(std::string_view value) {
  std::ostringstream out;
  for (unsigned char c : value) {
    switch (c) {
    case '\\': out << "\\\\"; break;
    case '"': out << "\\\""; break;
    case '\n': out << "\\n"; break;
    case '\r': out << "\\r"; break;
    case '\t': out << "\\t"; break;
    default:
      if (c < 0x20 || c >= 0x7f)
        out << "\\x" << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<unsigned>(c) << std::dec;
      else out << static_cast<char>(c);
    }
  }
  return out.str();
}
}

std::string CGenerator::identifier(std::string_view name) const {
  std::string result;
  for (unsigned char c : name)
    result.push_back(std::isalnum(c) || c == '_' ? static_cast<char>(c) : '_');
  if (result.empty() || std::isdigit(static_cast<unsigned char>(result.front())))
    result.insert(result.begin(), '_');
  return result;
}

std::string CGenerator::struct_name(ir::ModuleId module, ir::StructId id) const {
  const auto &structure = program_.get_module(module).structs.get(id);
  return "ayla_m" + std::to_string(module.index()) + "_" +
         identifier(program_.get_global().get_string(structure.name));
}

std::string CGenerator::enum_name(ir::ModuleId module, ir::StringId name) const {
  return "ayla_enum_m" + std::to_string(module.index()) + "_" +
         identifier(program_.get_global().get_string(name));
}

std::string CGenerator::function_name(ir::ModuleId module, ir::StringId name) const {
  return "ayla_m" + std::to_string(module.index()) + "_" +
         identifier(program_.get_global().get_string(name));
}

std::string CGenerator::value_name(ir::ValueId value) const {
  return "_v" + std::to_string(value.index());
}

std::string CGenerator::type_name(ir::TypeId id) const {
  if (!id.is_valid()) return "void";
  const auto &type = program_.get_global().get_type(id);
  switch (type.kind) {
  case ir::TypeKind::Void: return "void";
  case ir::TypeKind::Bool: return "bool";
  case ir::TypeKind::Char: return "char";
  case ir::TypeKind::Int: case ir::TypeKind::Int64: return "int64_t";
  case ir::TypeKind::UInt: case ir::TypeKind::UInt64: return "uint64_t";
  case ir::TypeKind::Int8: return "int8_t";
  case ir::TypeKind::Int16: return "int16_t";
  case ir::TypeKind::Int32: return "int32_t";
  case ir::TypeKind::UInt8: return "uint8_t";
  case ir::TypeKind::UInt16: return "uint16_t";
  case ir::TypeKind::UInt32: return "uint32_t";
  case ir::TypeKind::F32: return "float";
  case ir::TypeKind::F64: return "double";
  case ir::TypeKind::String: return "const char *";
  case ir::TypeKind::Pointer:
    return type_name(static_cast<const ir::PointerType &>(type).pointee) + " *";
  case ir::TypeKind::Array:
    return type_name(static_cast<const ir::ArrayType &>(type).element_type) + " *";
  case ir::TypeKind::Struct: {
    const auto &s = static_cast<const ir::StructType &>(type);
    return struct_name(s.module, s.id);
  }
  case ir::TypeKind::Enum: {
    const auto &e = static_cast<const ir::EnumType &>(type);
    return enum_name(e.module, e.name);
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
  const auto &type = program_.get_global().get_type(id);
  if (type.kind == ir::TypeKind::Pointer)
    collect_type(static_cast<const ir::PointerType &>(type).pointee, seen, ordered);
  else if (type.kind == ir::TypeKind::Array)
    collect_type(static_cast<const ir::ArrayType &>(type).element_type, seen, ordered);
  else if (type.kind == ir::TypeKind::Struct) {
    const auto &s = static_cast<const ir::StructType &>(type);
    for (const auto &field : program_.get_module(s.module).structs.get(s.id).fields)
      collect_type(field.type, seen, ordered);
  } else if (type.kind == ir::TypeKind::Enum) {
    const auto &e = static_cast<const ir::EnumType &>(type);
    for (const auto &variant : e.variants)
      for (auto payload : variant.payload) collect_type(payload, seen, ordered);
  } else if (type.kind == ir::TypeKind::Function) {
    const auto &f = static_cast<const ir::FunctionType &>(type);
    for (auto p : f.parameters) collect_type(p, seen, ordered);
    collect_type(f.return_type, seen, ordered);
  }
}

void CGenerator::emit_struct(ir::ModuleId module, const ir::Struct &structure) {
  const auto name = struct_name(module, structure.id);
  output_ << "struct " << name << " {\n";
  if (structure.fields.empty()) output_ << "  uint8_t _empty;\n";
  for (const auto &field : structure.fields)
    output_ << "  " << type_name(field.type) << " "
            << identifier(program_.get_global().get_string(field.name)) << ";\n";
  output_ << "};\n\n";
}

void CGenerator::emit_enum(const ir::EnumType &enumeration) {
  const auto name = enum_name(enumeration.module, enumeration.name);
  output_ << "struct " << name << " {\n  int32_t tag;\n";
  const bool has_payload = std::any_of(enumeration.variants.begin(), enumeration.variants.end(),
      [](const ir::EnumVariant &v) { return !v.payload.empty(); });
  if (has_payload) {
    output_ << "  union {\n";
    for (std::size_t i = 0; i < enumeration.variants.size(); ++i) {
      const auto &variant = enumeration.variants[i];
      if (variant.payload.empty()) continue;
      output_ << "    struct { ";
      for (std::size_t j = 0; j < variant.payload.size(); ++j)
        output_ << type_name(variant.payload[j]) << " _" << j << "; ";
      output_ << "} v" << i << ";\n";
    }
    output_ << "  } payload;\n";
  }
  output_ << "};\n\n";
}

void CGenerator::emit_types(const std::vector<ir::TypeId> &types) {
  // Forward declarations make pointer-recursive and cross-module types legal.
  std::unordered_set<std::string> declared;
  for (const auto &m : program_.get_modules()) {
    if (!m) continue;
    for (const auto &s : m->structs) {
      auto n = struct_name(m->id, s.id);
      if (declared.insert(n).second) output_ << "typedef struct " << n << " " << n << ";\n";
    }
  }
  for (auto id : types) {
    const auto &t = program_.get_global().get_type(id);
    if (t.kind != ir::TypeKind::Enum) continue;
    const auto &e = static_cast<const ir::EnumType &>(t);
    auto n = enum_name(e.module, e.name);
    if (declared.insert(n).second) output_ << "typedef struct " << n << " " << n << ";\n";
  }
  output_ << "\n";
  for (const auto &m : program_.get_modules()) {
    if (!m) continue;
    for (const auto &s : m->structs) emit_struct(m->id, s);
  }
  std::unordered_set<std::string> emitted;
  for (auto id : types) {
    const auto &t = program_.get_global().get_type(id);
    if (t.kind != ir::TypeKind::Enum) continue;
    const auto &e = static_cast<const ir::EnumType &>(t);
    if (emitted.insert(enum_name(e.module, e.name)).second) emit_enum(e);
  }
}

void CGenerator::emit_function_prototype(ir::ModuleId module, const ir::Function &function) {
  output_ << type_name(function.return_type) << " " << function_name(module, function.name) << "(";
  if (function.parameters.empty()) output_ << "void";
  for (std::size_t i = 0; i < function.parameters.size(); ++i) {
    if (i) output_ << ", ";
    output_ << type_name(function.parameters[i].type) << " _arg" << i;
  }
  output_ << ")";
}

void CGenerator::generate() {
  output_ << "/* Generated by Ayla. Do not edit. */\n"
             "#include <stdbool.h>\n#include <stdint.h>\n#include <stddef.h>\n\n";
  std::unordered_set<ir::TypeId> seen;
  std::vector<ir::TypeId> types;
  for (const auto &m : program_.get_modules()) {
    if (!m) continue;
    for (const auto &s : m->structs)
      for (const auto &field : s.fields) collect_type(field.type, seen, types);
    for (const auto &f : m->functions) {
      collect_type(f.return_type, seen, types);
      for (const auto &p : f.parameters) collect_type(p.type, seen, types);
    }
    for (const auto &v : m->values) collect_type(v.type, seen, types);
  }
  emit_types(types);

  for (const auto &m : program_.get_modules()) {
    if (!m) continue;
    for (const auto &f : m->functions) {
      emit_function_prototype(m->id, f);
      output_ << ";\n";
    }
  }
  output_ << "\n";

  for (const auto &m : program_.get_modules()) {
    if (!m) continue;
    for (const auto &f : m->functions) emit_function(m->id, f);
  }

  for (const auto &m : program_.get_modules()) {
    if (!m) continue;
    for (const auto &f : m->functions) {
      if (program_.get_global().get_string(f.name) != "main" || !f.parameters.empty()) continue;
      const auto kind = program_.get_global().get_type(f.return_type).kind;
      const auto name = function_name(m->id, f.name);
      if (kind == ir::TypeKind::Void)
        output_ << "int main(void) { " << name << "(); return 0; }\n";
      else if (kind == ir::TypeKind::Int || kind == ir::TypeKind::Int32 || kind == ir::TypeKind::Int64)
        output_ << "int main(void) { return (int)" << name << "(); }\n";
      return;
    }
  }
}

void CGenerator::emit_function(ir::ModuleId module_id, const ir::Function &function) {
  auto &module = program_.get_module(module_id);
  emit_function_prototype(module_id, function);
  output_ << " {\n";
  std::unordered_set<ir::ValueId> declared;
  for (const auto &p : function.parameters) {
    if (p.value.is_valid() && declared.insert(p.value).second)
      output_ << "  " << type_name(p.type) << " " << value_name(p.value) << ";\n";
  }
  for (auto bid : function.blocks) {
    if (!bid.is_valid()) continue;
    const auto &block = module.blocks.get(bid);
    for (auto iid : block.instructions) {
      if (!iid.is_valid()) continue;
      const auto &inst = module.instructions.get(iid);
      if (!inst.result.is_valid() || !declared.insert(inst.result).second) continue;
      auto type = module.values.get(inst.result).type;
      if (program_.get_global().get_type(type).kind != ir::TypeKind::Void)
        output_ << "  " << type_name(type) << " " << value_name(inst.result) << ";\n";
    }
  }
  output_ << "  int32_t _ayla_pred = -1;\n";
  for (std::size_t i = 0; i < function.parameters.size(); ++i)
    output_ << "  " << value_name(function.parameters[i].value) << " = _arg" << i << ";\n";
  if (function.entry.is_valid()) output_ << "  goto bb" << function.entry.index() << ";\n";
  for (auto bid : function.blocks) {
    if (!bid.is_valid()) continue;
    const auto &block = module.blocks.get(bid);
    current_block_ = bid;
    output_ << "bb" << bid.index() << ":;\n";
    for (auto iid : block.instructions)
      if (iid.is_valid()) emit_instruction(module_id, module.instructions.get(iid));
  }
  output_ << "}\n\n";
}

void CGenerator::emit_enum_construction(ir::ModuleId module_id, const ir::Instruction &inst) {
  const auto &module = program_.get_module(module_id);
  const auto type_id = module.values.get(inst.result).type;
  const auto &enumeration = static_cast<const ir::EnumType &>(program_.get_global().get_type(type_id));
  const auto tag = std::get_if<int64_t>(&inst.data);
  if (!tag || *tag < 0 || static_cast<std::size_t>(*tag) >= enumeration.variants.size()) return;
  const auto v = static_cast<std::size_t>(*tag);
  output_ << "  " << value_name(inst.result) << ".tag = " << v << ";\n";
  for (std::size_t i = 0; i < inst.operands.size(); ++i)
    output_ << "  " << value_name(inst.result) << ".payload.v" << v << "._" << i
            << " = " << value_name(inst.operands[i]) << ";\n";
}

void CGenerator::emit_enum_payload_extract(ir::ModuleId module_id, const ir::Instruction &inst) {
  const auto &module = program_.get_module(module_id);
  if (inst.operands.size() < 2 || !inst.result.is_valid()) return;
  const auto enum_id = module.values.get(inst.operands[0]).type;
  const auto &enumeration = static_cast<const ir::EnumType &>(program_.get_global().get_type(enum_id));
  const auto index = std::get_if<int64_t>(&inst.data);
  if (!index || *index < 0) return;
  const auto result_type = module.values.get(inst.result).type;
  output_ << "  switch (" << value_name(inst.operands[1]) << ") {\n";
  for (std::size_t i = 0; i < enumeration.variants.size(); ++i) {
    const auto &v = enumeration.variants[i];
    if (static_cast<std::size_t>(*index) >= v.payload.size() ||
        v.payload[static_cast<std::size_t>(*index)] != result_type) continue;
    output_ << "  case " << i << ": " << value_name(inst.result) << " = "
            << value_name(inst.operands[0]) << ".payload.v" << i << "._" << *index << "; break;\n";
  }
  output_ << "  default: __builtin_unreachable();\n  }\n";
}

void CGenerator::emit_instruction(ir::ModuleId module_id, const ir::Instruction &inst) {
  const auto &module = program_.get_module(module_id);
  const auto result = inst.result.is_valid() ? value_name(inst.result) : std::string{};
  const auto op = [&](std::size_t i) {
    return i < inst.operands.size() ? value_name(inst.operands[i]) : std::string("0");
  };
  const auto assign = [&](const std::string &expr) {
    if (inst.result.is_valid()) output_ << "  " << result << " = " << expr << ";\n";
    else output_ << "  " << expr << ";\n";
  };
  switch (inst.kind) {
  case ir::InstructionKind::Constant:
    assign(std::visit([](const auto &v) -> std::string {
      using T = std::decay_t<decltype(v)>;
      if constexpr (std::is_same_v<T, std::monostate>) return "0";
      else if constexpr (std::is_same_v<T, bool>) return v ? "true" : "false";
      else if constexpr (std::is_same_v<T, char>) return std::to_string(static_cast<unsigned char>(v));
      else if constexpr (std::is_same_v<T, std::string>) return "(const char *)\"" + escape_string(v) + "\"";
      else return std::to_string(v);
    }, inst.data));
    break;
  case ir::InstructionKind::Add: assign(op(0)+" + "+op(1)); break;
  case ir::InstructionKind::Sub: assign(op(0)+" - "+op(1)); break;
  case ir::InstructionKind::Mul: assign(op(0)+" * "+op(1)); break;
  case ir::InstructionKind::Div: assign(op(0)+" / "+op(1)); break;
  case ir::InstructionKind::Mod: assign(op(0)+" % "+op(1)); break;
  case ir::InstructionKind::And: assign(op(0)+" && "+op(1)); break;
  case ir::InstructionKind::Or: assign(op(0)+" || "+op(1)); break;
  case ir::InstructionKind::Equal: assign(op(0)+" == "+op(1)); break;
  case ir::InstructionKind::NotEqual: assign(op(0)+" != "+op(1)); break;
  case ir::InstructionKind::Less: assign(op(0)+" < "+op(1)); break;
  case ir::InstructionKind::LessEqual: assign(op(0)+" <= "+op(1)); break;
  case ir::InstructionKind::Greater: assign(op(0)+" > "+op(1)); break;
  case ir::InstructionKind::GreaterEqual: assign(op(0)+" >= "+op(1)); break;
  case ir::InstructionKind::Negate: assign("-"+op(0)); break;
  case ir::InstructionKind::Not: assign("!"+op(0)); break;
  case ir::InstructionKind::Call: {
    const auto target_module = inst.callee_module.is_valid() ? inst.callee_module : module_id;
    const auto &callee = program_.get_module(target_module).functions.get(inst.callee);
    std::string call = function_name(target_module, callee.name) + "(";
    for (std::size_t i = 0; i < inst.operands.size(); ++i) {
      if (i) call += ", ";
      call += op(i);
    }
    call += ")";
    if (program_.get_global().get_type(callee.return_type).kind == ir::TypeKind::Void)
      output_ << "  " << call << ";\n";
    else assign(call);
    break;
  }
  case ir::InstructionKind::Return:
    output_ << (inst.operands.empty() ? "  return;\n" : "  return " + op(0) + ";\n");
    break;
  case ir::InstructionKind::MakeStruct: {
    const auto &st = static_cast<const ir::StructType &>(program_.get_global().get_type(module.values.get(inst.result).type));
    const auto &decl = program_.get_module(st.module).structs.get(st.id);
    std::string expr = "(" + struct_name(st.module, st.id) + "){";
    for (std::size_t i = 0; i < inst.operands.size() && i < decl.fields.size(); ++i) {
      if (i) expr += ", ";
      expr += "." + identifier(program_.get_global().get_string(decl.fields[i].name)) + " = " + op(i);
    }
    expr += "}";
    assign(expr);
    break;
  }
  case ir::InstructionKind::ExtractField:
  case ir::InstructionKind::StoreField: {
    if (inst.operands.empty()) break;
    const auto base_type = module.values.get(inst.operands[0]).type;
    const auto &st = static_cast<const ir::StructType &>(program_.get_global().get_type(base_type));
    const auto &decl = program_.get_module(st.module).structs.get(st.id);
    const auto index = std::get_if<int64_t>(&inst.data);
    if (!index || *index < 0 || static_cast<std::size_t>(*index) >= decl.fields.size()) break;
    const auto field = identifier(program_.get_global().get_string(decl.fields[static_cast<std::size_t>(*index)].name));
    if (inst.kind == ir::InstructionKind::ExtractField) assign(op(0) + "." + field);
    else if (inst.operands.size() == 2) output_ << "  " << op(0) << "." << field << " = " << op(1) << ";\n";
    break;
  }
  case ir::InstructionKind::MakeEnum: emit_enum_construction(module_id, inst); break;
  case ir::InstructionKind::GetEnumTag: assign(op(0) + ".tag"); break;
  case ir::InstructionKind::ExtractEnumPayload: emit_enum_payload_extract(module_id, inst); break;
  case ir::InstructionKind::Branch:
    output_ << "  _ayla_pred = " << current_block_.index() << ";\n";
    if (inst.true_target.is_valid()) output_ << "  goto bb" << inst.true_target.index() << ";\n";
    break;
  case ir::InstructionKind::ConditionalBranch:
    if (inst.true_target.is_valid() && inst.false_target.is_valid())
      output_ << "  if (" << op(0) << ") { _ayla_pred = " << current_block_.index()
              << "; goto bb" << inst.true_target.index() << "; } else { _ayla_pred = "
              << current_block_.index() << "; goto bb" << inst.false_target.index() << "; }\n";
    break;
  case ir::InstructionKind::Phi:
    output_ << "  if (_ayla_pred == " << inst.true_target.index() << ") " << result << " = "
            << op(0) << "; else " << result << " = " << op(1) << ";\n";
    break;
  case ir::InstructionKind::Unreachable: output_ << "  __builtin_unreachable();\n"; break;
  case ir::InstructionKind::MakeInterface:
  case ir::InstructionKind::InterfaceCall:
    output_ << "  /* interface operation is not supported by this C backend yet */\n";
    if (inst.result.is_valid()) output_ << "  " << result << " = (" << type_name(module.values.get(inst.result).type) << ")0;\n";
    break;
  }
}

} // namespace celestia::codegen
