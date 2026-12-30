#pragma once

#include "celestia/middleend/hir/HirArena.hpp"
#include "celestia/middleend/hir/HirNode.hpp"

#include <unordered_map>
#include <unordered_set>

namespace celestia::hir {


struct HIR {
  Arena<Expression, ExprId> expressions;
  Arena<Statement, StmtId> statements;
  Arena<Declaration, DeclId> declarations;
  Arena<Pattern, PatternId> patterns;
  Arena<TypeExpression, TypeExprId> types;
  std::vector<DeclId> root_modules;
  std::vector<GenericInstantiation> generic_instantiations;
  // Specialized symbol -> human-readable origin, retained for diagnostics and IR dumps.
  std::unordered_map<semantic::SymbolId, std::string> specialization_debug_names;

  std::unordered_set<DeclId> invalid_declarations;

  void mark_invalid(DeclId id) {
    if (id.is_valid()) invalid_declarations.insert(id);
  }

  [[nodiscard]] bool is_invalid(DeclId id) const { return invalid_declarations.contains(id); }
};

} // namespace celestia::hir
