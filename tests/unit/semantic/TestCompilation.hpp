#pragma once

#include "ayla/bootstrap/LanguageBootstrap.hpp"
#include "ayla/language/AylaLanguage.hpp"
#include "celestia/compiler/CompilationRules.hpp"
#include "celestia/compiler/Compiler.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

class TestCompilation {
public:
  explicit TestCompilation(std::string_view source) : source_path_(make_source_path()), language_(ayla::language::create_definition()), compiler_(language_) {
    {
      std::ofstream file(source_path_);
      if (!file) { throw std::runtime_error("TestCompilation: could not create temporary source file"); }

      file << source;
    }

    ayla::language::LanguageBootstrap::bootstrap_builtin(compiler_.environment());

    unit_ = compiler_.add_script(source_path_.string());
    if (!unit_) { throw std::runtime_error("TestCompilation: could not load temporary source file"); }
  }

  TestCompilation(const TestCompilation &) = delete;
  TestCompilation &operator=(const TestCompilation &) = delete;

  ~TestCompilation() {
    std::error_code error;
    std::filesystem::remove(source_path_, error);
  }

  void run_parser() { compiler_.require(*unit_, celestia::compiler::StageId::Parser, celestia::compiler::CompilationRules::normal()); }

  void run_typechecker() { compiler_.require(*unit_, celestia::compiler::StageId::Check, celestia::compiler::CompilationRules::normal()); }

  const auto &diagnostics() const { return unit_->diagnostics.all(); }

  celestia::ast::RootNode *root() const { return unit_->root; }

  CompilerEnvironment &environment() { return compiler_.environment(); }

private:
  static std::filesystem::path make_source_path() {
    static std::atomic_uint64_t next_id{0};

    return std::filesystem::temp_directory_path() / ("ayla_typechecker_test_" + std::to_string(next_id++) + ".ayla");
  }

  std::filesystem::path source_path_;
  celestia::LanguageDefinition language_;
  celestia::compiler::Compiler compiler_;
  celestia::compiler::CompilationUnit *unit_ = nullptr;
};
