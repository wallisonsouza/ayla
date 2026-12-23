#pragma once

#include "celestia/core/token/Location.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"

#include <string>
#include <vector>

namespace celestia::hir {

enum class Kind {
  Program,
  Module,
  Function,
  Variable,
  Parameter,
  Block,
  Identifier,
  NumberLiteral,
  StringLiteral,
  BooleanLiteral,
  Binary,
  Call,
  Assignment,
  If,
  While,
  Return,
  ExpressionStatement,
  Unknown
};

// HIR owns its structure and never retains AST pointers. Semantic handles are
// stable references into the compilation's semantic environment.
struct Node {
  Kind kind = Kind::Unknown;
  SourceSlice slice{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();
  semantic::ModuleId module = semantic::ModuleId::invalid();
  std::string text;
  bool boolean = false;
  std::vector<Node> children;
};

struct Program {
  std::vector<Node> modules;
};

} // namespace celestia::hir
