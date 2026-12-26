#pragma once
#include "celestia/module/ModuleId.hpp"
#include <filesystem>

namespace celestia::module {
class ModuleIndex {
public:
  void add(ModuleId module, std::filesystem::path file) {
    auto &files = providers_[module];

    for (const auto &existing : files) {
      if (existing == file) return;
    }

    files.push_back(std::move(file));
  }

  const std::vector<std::filesystem::path> &files(ModuleId module) const {
    static const std::vector<std::filesystem::path> empty;

    auto it = providers_.find(module);

    if (it == providers_.end()) return empty;

    return it->second;
  }

private:
  std::unordered_map<ModuleId, std::vector<std::filesystem::path>> providers_;
};
} // namespace celestia::module
