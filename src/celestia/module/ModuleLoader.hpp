#pragma once

#include "celestia/compiler/CompilationUnit.hpp"

#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

namespace celestia::compiler {
class Compiler;
}

namespace celestia::module {

class ModuleLoader {
public:
  bool load(compiler::Compiler &compiler, compiler::CompilationUnit &root);

  const std::vector<compiler::CompilationUnitId> &loaded_units() const {
    return loaded_units_;
  }

private:
  bool load_unit(compiler::Compiler &compiler, compiler::CompilationUnit &unit);
  bool load_module(compiler::Compiler &compiler, ModuleId module_id);
  bool load_file(compiler::Compiler &compiler, const std::filesystem::path &file);

private:
  std::unordered_set<std::string> loaded_files_;
  std::unordered_set<std::string> loading_files_;
  std::vector<compiler::CompilationUnitId> loaded_units_;
};

} // namespace celestia::module
