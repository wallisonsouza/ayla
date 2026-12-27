#pragma once

#include "celestia/compiler/CompilationUnit.hpp"

#include <filesystem>
#include <string>
#include <unordered_set>

namespace celestia::compiler {
class Compiler;
}

namespace celestia::module {

class ModuleLoader {
public:
  bool load(compiler::Compiler &compiler, compiler::CompilationUnit &root);

private:
  bool load_unit(compiler::Compiler &compiler, compiler::CompilationUnit &unit);

  bool load_module(compiler::Compiler &compiler, ModuleId module_id);

  bool load_file(compiler::Compiler &compiler, const std::filesystem::path &file);

private:
  std::unordered_set<std::string> loaded_files_;
  std::unordered_set<std::string> loading_files_;
};

} // namespace celestia::module