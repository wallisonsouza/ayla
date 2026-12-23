#pragma once

#include "celestia/compiler/ContextStack.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/scope/Scope.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <string_view>
#include <vector>

namespace celestia::semantic {

enum class DeclareResultKind {
  Success,
  Redeclaration,
  InvalidScope,
  CreationFailed,
};

struct DeclareResult {
  DeclareResultKind kind;
  SymbolId symbol = SymbolId::invalid();
};

class SymbolCollector {
public:
  explicit SymbolCollector(SemanticContext &context);

  void collect();

private:
  SemanticContext &context;
  hir::HIR &hir_;

  SymbolId declare_symbol(std::string_view name, SymbolKind kind,
                          Visibility visibility, SourceSlice slice);

  ScopeId enter_scope(core::ScopeKind kind);
  Visibility declaration_visibility(const std::vector<hir::Modifier> &modifiers) const;

  void collect_module(hir::ModuleDeclaration &node);
  void collect_declaration(hir::DeclId id);
  void collect_function(hir::FunctionDeclaration &node);
  void collect_variable(hir::VariableDeclaration &node);
  void collect_struct(hir::StructDeclaration &node);
  void collect_enum(hir::EnumDeclaration &node);
  void collect_capability(hir::CapabilityDeclaration &node);
  void collect_implementation(hir::ImplementationDeclaration &node);
  void collect_type(hir::TypeDeclaration &node);
  void collect_module_init(hir::ModuleInitDeclaration &node);

  void collect_generic_parameters(std::vector<hir::GenericParameter> &parameters);
  void collect_pattern(hir::PatternId id, SymbolKind kind);
  void collect_block(hir::BlockExpression &block);
  void collect_statement(hir::StmtId id);
  void collect_expression(hir::ExprId id);
};

} // namespace celestia::semantic
