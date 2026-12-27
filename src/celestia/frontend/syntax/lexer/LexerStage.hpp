#include "celestia/compiler/CompilationUnit.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/frontend/syntax/lexer/Lexer.hpp"
#include "celestia/frontend/syntax/lexer/LexerContext.hpp"

namespace celestia::compiler {
class LexerStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) override {

    LexerContext ctx(compiler.environment().language, unit.source, unit.tokens);

    Lexer lexer(ctx);

    lexer.tokenize();
  }
};
} // namespace celestia::syntax
