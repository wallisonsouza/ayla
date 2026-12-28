#pragma once

#include "celestia/compiler/ContextStack.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"
#include "celestia/module/Module.hpp"

namespace celestia::semantic {

class Resolver {
public:
  explicit Resolver(SemanticContext &context);

  void resolve_root();

private:
  SemanticContext &context;
  hir::HIR &hir_;
  ContextStack<ScopeId> stack;
  module::ModuleId current_module = module::ModuleId::invalid();

  void resolve_declaration(hir::DeclId id);
  void resolve_expression(hir::ExprId id);
  void resolve_statement(hir::StmtId id);
  void resolve_pattern(hir::PatternId id);
  void resolve_type(hir::TypeExprId id);

  SymbolId require_symbol(const hir::Name &name, ScopeId scope_id);
  SymbolId resolve_qualified_symbol(const hir::Name &name);
  void set_owner(SymbolId symbol);
  void resolve_module(hir::ModuleDeclaration &node);
  void resolve_import(hir::ImportDeclaration &node);
  void resolve_function(hir::FunctionDeclaration &node);
  void resolve_block(hir::BlockExpression &node);
};

} // namespace celestia::semantic
