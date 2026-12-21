#pragma once

#include <iosfwd>

#include "celestia/middleend/ir/IRProgram.hpp"

namespace celestia::debug {

class IRDumper {
public:
  explicit IRDumper(std::ostream &out);

  void dump(const ir::IRProgram &program);

private:
  void dump_module(const ir::IRProgram &program, const ir::IRModule &module);
  void dump_type(const ir::IRGlobalContext &global, ir::TypeId id);
  void dump_instruction(const ir::IRGlobalContext &global, const ir::IRModule &module, const ir::Instruction &instruction);

  std::ostream &out;
};

} // namespace celestia::debug
