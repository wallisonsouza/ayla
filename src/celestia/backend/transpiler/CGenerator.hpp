#pragma once

#include "celestia/middleend/ir/IRContext.hpp"
#include "celestia/middleend/ir/IRIds.hpp"
#include "celestia/middleend/ir/IRProgram.hpp"
#include "celestia/middleend/ir/Value.hpp"

#include <ostream>
#include <string_view>
#include <vector>
#include <string>
#include <unordered_set>

namespace celestia::codegen {

class CGenerator {
public:
  CGenerator(std::ostream &out, ir::IRProgram &program) : out(out), program(program) {}
  void generate();

private:
  std::ostream &out;
  ir::IRProgram &program;
  std::unordered_set<ir::ModuleId> generated;
  ir::BlockId current_block_ = ir::BlockId::invalid();

  void collect_type(ir::TypeId id, std::unordered_set<ir::TypeId> &seen,
                    std::vector<ir::TypeId> &ordered);
  std::string type_name(ir::TypeId id) const;
  std::string struct_name(ir::ModuleId module, ir::StructId structure) const;
  std::string enum_name(ir::ModuleId module, ir::StringId name) const;
  std::string function_name(ir::ModuleId module, ir::StringId name) const;
  std::string identifier(std::string_view name) const;
  std::string value_name(ir::ValueId value) const;
  void generate_type_declarations(const std::vector<ir::TypeId> &types);
  void generate_struct(ir::ModuleId module, const ir::Struct &structure);
  void generate_enum(const ir::EnumType &enumeration);
  void generate_function_declaration(ir::ModuleId module, const ir::Function &function);
  void generate_function(ir::ModuleId module, const ir::Function &function);
  void generate_instruction(ir::ModuleId module, const ir::Instruction &instruction);
  void generate_enum_payload_extract(ir::ModuleId module, const ir::Instruction &instruction);
  void generate_enum_construction(ir::ModuleId module, const ir::Instruction &instruction);
};

} // namespace celestia::codegen
