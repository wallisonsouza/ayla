#pragma once

#include "celestia/middleend/ir/IRProgram.hpp"
#include "celestia/middleend/ir/Value.hpp"

#include <ostream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace celestia::codegen {

class CGenerator {
public:
  CGenerator(std::ostream &output, ir::IRProgram &program)
      : output_(output), program_(program) {}

  void generate();

private:
  std::ostream &output_;
  ir::IRProgram &program_;
  ir::BlockId current_block_ = ir::BlockId::invalid();

  std::string identifier(std::string_view name) const;
  std::string type_name(ir::TypeId type) const;
  std::string struct_name(ir::ModuleId module, ir::StructId structure) const;
  std::string enum_name(ir::ModuleId module, ir::StringId name) const;
  std::string function_name(ir::ModuleId module, ir::StringId name) const;
  std::string value_name(ir::ValueId value) const;

  void collect_type(ir::TypeId type, std::unordered_set<ir::TypeId> &seen,
                    std::vector<ir::TypeId> &ordered);
  void emit_types(const std::vector<ir::TypeId> &types);
  void emit_struct(ir::ModuleId module, const ir::Struct &structure);
  void emit_enum(const ir::EnumType &enumeration);
  void emit_function_prototype(ir::ModuleId module, const ir::Function &function);
  void emit_function(ir::ModuleId module, const ir::Function &function);
  void emit_instruction(ir::ModuleId module, const ir::Instruction &instruction);
  void emit_enum_payload_extract(ir::ModuleId module, const ir::Instruction &instruction);
  void emit_enum_construction(ir::ModuleId module, const ir::Instruction &instruction);
};

} // namespace celestia::codegen
