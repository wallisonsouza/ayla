#pragma once

namespace celestia::compiler {

class CompilationUnit;
class Compiler;

class Stage {
public:
  virtual ~Stage() = default;

  virtual void run(Compiler &compiler, CompilationUnit &unit) = 0;
};
} // namespace celestia::compiler
