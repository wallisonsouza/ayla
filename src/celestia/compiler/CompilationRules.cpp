#include "CompilationRules.hpp"

#include "celestia/backend/transpiler/CTranspilerStage.hpp"
#include "celestia/frontend/semantic/checker/CheckStage.hpp"
#include "celestia/frontend/semantic/collector/SymbolCollectorStage.hpp"
#include "celestia/frontend/semantic/resolver/ResolverStage.hpp"
#include "celestia/frontend/syntax/lexer/LexerStage.hpp"
#include "celestia/frontend/syntax/parser/ParserStage.hpp"
#include "celestia/frontend/semantic/module/ModuleSetupStage.hpp"
#include "celestia/middleend/hir/HirBuilderStage.hpp"
#include "celestia/middleend/lowering/LoweringStage.hpp"
#include "celestia/middleend/ir/verifier/IRVerifierStage.hpp"
#include "celestia/middleend/monomorphization/MonomorphizationStage.hpp"

namespace celestia::compiler {

CompilationRules CompilationRules::discovery() {
  CompilationRules rules;

  rules.add<LexerStage>(StageId::Lex, {});
  rules.add<ParserStage>(StageId::Parser, {StageId::Lex});
  rules.add<HirBuilderStage>(StageId::HIRBuild, {StageId::Parser});

  return rules;
}

CompilationRules CompilationRules::normal() {

  CompilationRules rules;

  rules.add<LexerStage>(StageId::Lex, {});

  rules.add<ParserStage>(StageId::Parser, {StageId::Lex});

  rules.add<HirBuilderStage>(StageId::HIRBuild, {StageId::Parser});

  rules.add<ModuleSetupStage>(StageId::ModuleSetup, {StageId::HIRBuild});

  rules.add<SymbolCollectorStage>(StageId::SymbolCollector, {StageId::ModuleSetup});

  rules.add<ResolverStage>(StageId::Resolver, {StageId::SymbolCollector});

  rules.add<CheckStage>(StageId::Check, {StageId::Resolver});

  rules.add<MonomorphizationStage>(StageId::Monomorphization, {StageId::Check});

  rules.add<LoweringStage>(StageId::Lowering, {StageId::Monomorphization});

  rules.add<IRVerifierStage>(StageId::IRVerify, {StageId::Lowering});

  rules.add<CTranspileStage>(StageId::Transpile, {StageId::IRVerify});

  return rules;
}

} // namespace celestia::compiler