#pragma once

#include "celestia/module/ModuleId.hpp"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace celestia::module {

enum class ModuleState : uint8_t {
  None = 0,
  Discovered = 1 << 0,
  Loading = 1 << 1,
  Parsed = 1 << 2,
  Resolved = 1 << 3,
  Checked = 1 << 4,
  Lowered = 1 << 5,
  Failed = 1 << 6,
};

constexpr ModuleState operator|(ModuleState a, ModuleState b) { return static_cast<ModuleState>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b)); }

constexpr ModuleState operator&(ModuleState a, ModuleState b) { return static_cast<ModuleState>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b)); }

constexpr ModuleState operator~(ModuleState a) { return static_cast<ModuleState>(~static_cast<uint8_t>(a)); }

class Module {

public:
  Module(std::string name, ModuleId parent = ModuleId::invalid()) : name_(std::move(name)), parent_(parent) {}

  std::string_view name() const { return name_; }

  ModuleId parent_id() const { return parent_; }

  void add_import(ModuleId module) { imports_.push_back(module); }

  const std::vector<ModuleId> &imports() const { return imports_; }

  ModuleState state() const { return state_; }

  bool has_state(ModuleState state) const { return (static_cast<uint8_t>(state_ & state) == static_cast<uint8_t>(state)); }

  void add_state(ModuleState state) { state_ = state_ | state; }

  void remove_state(ModuleState state) { state_ = static_cast<ModuleState>(static_cast<uint8_t>(state_) & ~static_cast<uint8_t>(state)); }

private:
  std::string name_;

  ModuleId parent_ = ModuleId::invalid();

  std::vector<ModuleId> imports_;

  ModuleState state_ = ModuleState::Discovered;
};

} // namespace celestia::module