#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/Stage.hpp"
#include "celestia/frontend/syntax/parser/Parser.hpp"
#include "celestia/frontend/syntax/parser/ParserContext.hpp"

namespace celestia::compiler {
class ParserStage : public Stage {
public:
  void run(Compiler &compiler, CompilationUnit &unit) {

    celestia::syntax::ParseContext context(unit, compiler.environment());
    celestia::syntax::Parser parser(context);

    parser.run();
  }
};

} // namespace celestia::compiler
