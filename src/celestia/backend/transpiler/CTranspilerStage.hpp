#pragma once

#include "celestia/backend/transpiler/CGenerator.hpp"
#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"

#include <filesystem>
#include <fstream>

namespace celestia::compiler {

class CTranspileStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &) override {
    if (compiler.c_transpilation_done() || !compiler.ir_verification_errors().empty()) return;

    const std::filesystem::path output_directory = "out";
    std::error_code error;
    std::filesystem::create_directories(output_directory, error);
    if (error) return;

    std::ofstream output(output_directory / "ayla_generated.c");
    if (!output) return;

    celestia::codegen::CGenerator generator(output, compiler.ir_program());
    generator.generate();
    output.flush();
    if (output) compiler.mark_c_transpilation_done();
  }
};

} // namespace celestia::compiler
