#include "celestia/middleend/ir/opt/CFGSimplifier.hpp"

#include <algorithm>
#include <unordered_set>
#include <vector>

namespace celestia::ir {
namespace {

bool is_branch(const Instruction &instruction) {
  return instruction.kind == InstructionKind::Branch;
}

bool is_terminator(const Instruction &instruction) {
  return instruction.kind == InstructionKind::Branch ||
         instruction.kind == InstructionKind::ConditionalBranch ||
         instruction.kind == InstructionKind::Return;
}

} // namespace

void CFGSimplifier::run() {
  for (const auto &module_ptr : program_.get_modules()) {
    if (!module_ptr) continue;
    auto &module = *module_ptr;
    for (auto &function : module.functions) {
      while (simplify_function(module, function)) {
      }
    }
  }
}

bool CFGSimplifier::simplify_function(IRModule &module, Function &function) {
  for (const auto candidate : function.blocks) {
    if (!candidate.is_valid() || candidate == function.entry ||
        candidate.index() >= module.blocks.size())
      continue;

    const auto &block = module.blocks.get(candidate);
    if (block.instructions.size() != 1) continue;

    const auto branch_id = block.instructions.front();
    if (!branch_id.is_valid() || branch_id.index() >= module.instructions.size())
      continue;

    const auto &branch = module.instructions.get(branch_id);
    if (!is_branch(branch) || !branch.true_target.is_valid() ||
        branch.true_target == candidate ||
        branch.true_target.index() >= module.blocks.size())
      continue;

    const auto target = branch.true_target;
    BlockId predecessor = BlockId::invalid();
    size_t predecessor_count = 0;

    for (const auto block_id : function.blocks) {
      if (!block_id.is_valid() || block_id.index() >= module.blocks.size())
        continue;
      const auto &source = module.blocks.get(block_id);
      if (source.instructions.empty()) continue;
      const auto terminator_id = source.instructions.back();
      if (!terminator_id.is_valid() ||
          terminator_id.index() >= module.instructions.size())
        continue;

      const auto &terminator = module.instructions.get(terminator_id);
      bool reaches_candidate = false;
      if (terminator.kind == InstructionKind::Branch)
        reaches_candidate = terminator.true_target == candidate;
      else if (terminator.kind == InstructionKind::ConditionalBranch)
        reaches_candidate = terminator.true_target == candidate ||
                            terminator.false_target == candidate;

      if (reaches_candidate && block_id != predecessor) {
        predecessor = block_id;
        ++predecessor_count;
      }
    }

    if (predecessor_count != 1 || !predecessor.is_valid() ||
        predecessor == target)
      continue;

    // A Phi in the destination may name the forwarding block as its
    // predecessor. Replacing it is safe only if the new predecessor is not
    // already one of that Phi's incoming blocks.
    bool phi_conflict = false;
    const auto &destination = module.blocks.get(target);
    for (const auto instruction_id : destination.instructions) {
      if (!instruction_id.is_valid() ||
          instruction_id.index() >= module.instructions.size())
        continue;
      const auto &instruction = module.instructions.get(instruction_id);
      if (instruction.kind != InstructionKind::Phi) break;
      const bool names_candidate = instruction.true_target == candidate ||
                                   instruction.false_target == candidate;
      const bool names_predecessor = instruction.true_target == predecessor ||
                                     instruction.false_target == predecessor;
      if (names_candidate && names_predecessor) {
        phi_conflict = true;
        break;
      }
    }
    if (phi_conflict) continue;

    // Redirect every CFG edge that targets the forwarding block.
    for (const auto block_id : function.blocks) {
      if (!block_id.is_valid() || block_id.index() >= module.blocks.size())
        continue;
      auto &source = module.blocks.get(block_id);
      for (const auto instruction_id : source.instructions) {
        if (!instruction_id.is_valid() ||
            instruction_id.index() >= module.instructions.size())
          continue;
        auto &instruction = module.instructions.get(instruction_id);
        if (instruction.true_target == candidate)
          instruction.true_target = target;
        if (instruction.false_target == candidate)
          instruction.false_target = target;
      }
    }

    // The Phi values stay unchanged; only the incoming predecessor label
    // changes because the forwarding block has no definitions.
    for (auto &instruction : module.instructions) {
      if (instruction.kind != InstructionKind::Phi) continue;
      if (instruction.true_target == candidate)
        instruction.true_target = predecessor;
      if (instruction.false_target == candidate)
        instruction.false_target = predecessor;
    }

    function.blocks.erase(
        std::remove(function.blocks.begin(), function.blocks.end(), candidate),
        function.blocks.end());
    return true;
  }

  return false;
}

} // namespace celestia::ir
