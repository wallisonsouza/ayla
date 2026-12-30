#pragma once

#include "celestia/compiler/CompilationRules.hpp"
#include "celestia/compiler/CompilationUnit.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace celestia::compiler {

class Compiler;

class CompilationPipeline {
public:
  explicit CompilationPipeline(Compiler &compiler) : compiler_(compiler) {}

  void require(CompilationUnit &unit, StageId target, const CompilationRules &rules) {
    if (!active_units_.insert(unit.id).second) { throw std::runtime_error("CompilationPipeline: cyclic module dependency"); }

    ensure(unit, target, rules);
    active_units_.erase(unit.id);
  }

  // Execute a stage pipeline across a set of compilation units.
  // The stage order is global: every unit completes a stage before the
  // next stage starts. This is required for cross-module symbol collection
  // and name resolution.
  void require_all(const std::vector<CompilationUnit *> &units, StageId target, const CompilationRules &rules) {
    std::vector<StageId> order;
    std::unordered_set<StageId> visited;
    std::unordered_set<StageId> active;

    collect_stage_order(target, rules, visited, active, order);

    for (const auto stage : order) {
      for (auto *unit : units) {
        if (unit) require(*unit, stage, rules);
      }

      // A stage may report errors in any compilation unit. Do not execute
      // later stages (especially lowering/transpilation) with invalid HIR.
      const bool has_errors = std::any_of(units.begin(), units.end(), [](const CompilationUnit *unit) {
        return unit && unit->diagnostics.has_errors();
      });
      if (has_errors) return;
    }
  }

private:
  void collect_stage_order(StageId id, const CompilationRules &rules, std::unordered_set<StageId> &visited, std::unordered_set<StageId> &active, std::vector<StageId> &order) const {
    if (visited.contains(id)) return;

    if (!active.insert(id).second) { throw std::runtime_error("CompilationPipeline: cyclic stage dependency: " + std::string(stage_name(id))); }

    const auto *rule = rules.find(id);
    if (!rule) { throw std::runtime_error("CompilationPipeline: stage not found: " + std::string(stage_name(id))); }

    if (!rule->stage) { throw std::runtime_error("CompilationPipeline: stage is null: " + std::string(stage_name(id))); }

    for (const auto dependency : rule->dependencies) { collect_stage_order(dependency, rules, visited, active, order); }

    active.erase(id);
    visited.insert(id);
    order.push_back(id);
  }

  void ensure(CompilationUnit &unit, StageId target, const CompilationRules &rules) {
    auto &completed = completed_[unit.id];
    auto &active = active_stages_[unit.id];

    if (completed.contains(target)) return;

    if (!active.insert(target).second) { throw std::runtime_error("CompilationPipeline: cyclic stage dependency: " + std::string(stage_name(target))); }

    const StageRule *rule = rules.find(target);

    if (!rule) {
      active.erase(target);
      throw std::runtime_error("CompilationPipeline: stage not found: " + std::string(stage_name(target)));
    }

    if (!rule->stage) {
      active.erase(target);
      throw std::runtime_error("CompilationPipeline: stage is null: " + std::string(stage_name(target)));
    }

    for (const StageId dependency : rule->dependencies) { ensure(unit, dependency, rules); }

    // A dependency may have emitted a diagnostic. Never run a dependent
    // stage on invalid input.
    if (unit.diagnostics.has_errors()) {
      active.erase(target);
      return;
    }

    if (!completed.contains(target)) {
      rule->stage->run(compiler_, unit);
      completed.insert(target);
    }

    active.erase(target);
  }

private:
  Compiler &compiler_;
  std::unordered_set<CompilationUnitId> active_units_;
  std::unordered_map<CompilationUnitId, std::unordered_set<StageId>> completed_;
  std::unordered_map<CompilationUnitId, std::unordered_set<StageId>> active_stages_;
};

} // namespace celestia::compiler
