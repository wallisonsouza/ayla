#pragma once

#include <iostream>
#include <string>
#include <vector>

#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/middleend/ir/verifier/IRVerifier.hpp"

namespace celestia::compiler {

class IRVerifierStage final : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &) override {
    if (verified_) return;
    verified_ = true;

    ir::IRVerifier verifier(compiler.ir_program());
    errors_ = verifier.verify();
    compiler.set_ir_verification_errors(errors_);

    if (!errors_.empty()) {
      std::cerr << "IR verification failed:\n";
      for (const auto &error : errors_)
        std::cerr << "  - " << error << '\n';
    } else {
      std::cout << "[IRVerifier] IR validation passed\n";
    }
  }

private:
  bool verified_ = false;
  std::vector<std::string> errors_;
};

} // namespace celestia::compiler
