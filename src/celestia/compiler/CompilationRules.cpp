#include "CompilationRules.hpp"

#include "celestia/compiler/stages/CTranspilerStage.hpp"
#include "celestia/compiler/stages/CheckStage.hpp"
#include "celestia/compiler/stages/LexerStage.hpp"
#include "celestia/compiler/stages/LoweringStage.hpp"
#include "celestia/compiler/stages/ModuleDiscovery.hpp"
#include "celestia/compiler/stages/ParserStage.hpp"
#include "celestia/compiler/stages/ResolverStage.hpp"
#include "celestia/compiler/stages/SymbolCollectorStage.hpp"

CompilationRules CompilationRules::discovery() {

  CompilationRules rules;

  rules.add<LexerStage>(StageId::Lex, {});

  rules.add<ParserStage>(StageId::Parser, {StageId::Lex});

  return rules;
}

CompilationRules CompilationRules::normal() {

  CompilationRules rules;

  rules.add<LexerStage>(StageId::Lex, {});

  rules.add<ParserStage>(StageId::Parser, {StageId::Lex});

  rules.add<celestia::semantic::SymbolCollectorStage>(StageId::SymbolCollector, {StageId::Parser});

  rules.add<celestia::semantic::ResolverStage>(StageId::Resolver, {StageId::SymbolCollector});

  rules.add<celestia::semantic::CheckStage>(StageId::Check, {StageId::Resolver});

  rules.add<LoweringStage>(StageId::Lowering, {StageId::Check});

  rules.add<CTranspileStage>(StageId::Transpile, {StageId::Lowering});

  return rules;
}