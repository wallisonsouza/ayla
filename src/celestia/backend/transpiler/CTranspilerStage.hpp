#include "celestia/backend/transpiler/CTranspilerStage.hpp"

#include <filesystem>
#include <fstream>

namespace celestia::compiler {

void CTranspileStage::run(Compiler &compiler, CompilationUnit &) {
  if (compiler.c_transpilation_done()) return;
  if (!compiler.ir_verification_errors().empty()) return;

  const std::filesystem::path output_directory = "out";
  std::error_code error;
  std::filesystem::create_directories(output_directory, error);
  if (error) return;

  const auto output_path = output_directory / "ayla_generated.c";
  std::ofstream output(output_path);
  if (!output) return;

  celestia::codegen::CGenerator generator(output, compiler.ir_program());
  generator.generate();
  output.flush();
  if (output) compiler.mark_c_transpilation_done();
}

} // namespace celestia::compiler
