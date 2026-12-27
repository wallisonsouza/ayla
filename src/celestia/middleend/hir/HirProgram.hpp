#pragma once

#include "celestia/middleend/hir/HirArena.hpp"
#include "celestia/middleend/hir/HirNode.hpp"

#include <unordered_set>

namespace celestia::hir {

struct GenericInstantiation {
  semantic::SymbolId function = semantic::SymbolId::invalid();
  std::vector<semantic::TypeId> arguments;
  semantic::SymbolId specialized_symbol = semantic::SymbolId::invalid();
  DeclId specialized_declaration{};
};

struct HIR {
  Arena<Expression, ExprId> expressions;
  Arena<Statement, StmtId> statements;
  Arena<Declaration, DeclId> declarations;
  Arena<Pattern, PatternId> patterns;
  Arena<TypeExpression, TypeExprId> types;
  std::vector<DeclId> root_modules;
  std::vector<GenericInstantiation> generic_instantiations;

  std::unordered_set<DeclId> invalid_declarations;

  void mark_invalid(DeclId id) {
    if (id.is_valid()) invalid_declarations.insert(id);
  }

  [[nodiscard]] bool is_invalid(DeclId id) const { return invalid_declarations.contains(id); }
};

} // namespace celestia::hir
