#include "ayla/AylaMain.hpp"
#include "ayla/bootstrap/LanguageBootstrap.hpp"
#include "ayla/language/AylaLanguage.hpp"
#include "celestia/compiler/Compiler.hpp"
#include "celestia/compiler/ModuleIndexer.hpp"
#include "celestia/diagnostic/diagnostic_debug.hpp"
#include "debug/ast/AstDumper.hpp"
#include "debug/hir/HirDumper.hpp"
#include "debug/ir/IRDumper.hpp"
#include "debug/lexer/TokenDumper.hpp"
#include <memory.h>

int AylaApplication::run(const CommandLine &cmd) {

  if (cmd.command != Command::Run) return 0;

  auto lang = ayla::language::create_definition();

  celestia::compiler::Compiler compiler(lang);

  ayla::language::LanguageBootstrap::bootstrap_builtin(compiler.environment());

  compiler.environment().root = "../src/ayla/src/";

  ModuleIndexer::run(compiler.environment());

  auto *user = compiler.add_script(*cmd.input);

  if (!user) {
    std::cerr << "script not found: " << *cmd.input << '\n';
    return 1;
  }

  // Run the complete pipeline, including IR verification and C transpilation.
  compiler.require(*user, celestia::compiler::StageId::Transpile, celestia::compiler::CompilationRules::normal());

  bool has_errors = false;
  for (auto &unit : compiler.environment().units.all()) {
    if (!unit) continue;
    has_errors |= unit->diagnostics.has_errors();
    for (auto &diag : unit->diagnostics.all()) { diagnostic::print_diagnostic(diag, unit->source, compiler.environment()); }
  }

  // Do not print or expose a partial IR when any compilation unit failed.
  if (has_errors) return 1;

  const auto &ir_errors = compiler.ir_verification_errors();
  if (!ir_errors.empty()) {
    std::cerr << "error: generated IR is invalid; backend execution was stopped\n";
    return 1;
  }

  celestia::debug::IRDumper ir_dump(std::cout);
  ir_dump.dump(compiler.ir_program());

  for (auto &unit : compiler.environment().units.all()) {

    celestia::debug::AstDumper ast_dump;
    ast_dump.dump(unit->root);

    celestia::debug::HirDumper hir_dump;
    if (unit->hir) hir_dump.dump(compiler.environment(), *unit->hir);

    // celestia::debug::TokenDumper token_dump;
    // token_dump.dump(unit->tokens, unit->source.buffer);
  }

  // celestia::debug::AstDumper dump;`
  // dump.dump(user->_root);

  return 0;
}