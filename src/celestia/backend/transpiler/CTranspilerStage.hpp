#include "celestia/backend/transpiler/CGenerator.hpp"
#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include <filesystem>
#include <fstream>

namespace celestia::compiler {
class CTranspileStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {
    // Never allow backend work to proceed when the IR verifier rejected the program.
    if (!compiler.ir_verification_errors().empty()) return;

    // std::filesystem::path output_dir = "out";

    // std::filesystem::create_directories(output_dir);

    // std::filesystem::path source = unit.source.path;

    // std::filesystem::path output = output_dir / source.filename();

    // output.replace_extension(".c");

    // std::ofstream out(output);

    // if (!out) return;

    // celestia::codegen::CGenerator generator(out, compiler.program);

    // generator.generate();
  }
};
} // namespace celestia::compiler
