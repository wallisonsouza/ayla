#pragma once

#include "celestia/middleend/ir/InstructionKind.hpp"
#include "celestia/middleend/ir/IRIds.hpp"
#include <string>
#include <variant>
#include <vector>

namespace celestia::ir {
struct Instruction {
  InstructionId id;
  InstructionKind kind;
  ModuleId callee_module = ModuleId::invalid();
  FunctionId callee = FunctionId::invalid();
  ValueId result = ValueId::invalid();
  std::vector<ValueId> operands;
  BlockId true_target = BlockId::invalid();
  BlockId false_target = BlockId::invalid();
  std::variant<std::monostate,bool,char,int64_t,uint64_t,float,double,std::string> data;
};
} // namespace celestia::ir
