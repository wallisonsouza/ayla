#pragma once

#include "PatternNode.hpp"
#include "celestia/ast/ASTFwd.hpp"
#include "celestia/ast/expression/Expression.hpp"
#include "celestia/ast/names/Identifier.hpp"
#include "celestia/ast/types/Type.hpp"
#include <utility>
#include <vector>

namespace celestia::ast {

struct EnumVariantPattern : PatternNode {
  QualifiedName *name;
  std::vector<PatternNode *> arguments;

  EnumVariantPattern(QualifiedName *name, std::vector<PatternNode *> arguments)
      : PatternNode(NodeKind::EnumVariantPattern), name(name), arguments(std::move(arguments)) {}
};

struct LiteralPattern : PatternNode {
  Expression *value;

  explicit LiteralPattern(Expression *value)
      : PatternNode(NodeKind::LiteralPattern), value(value) {}
};

struct WildcardPattern : PatternNode {
  WildcardPattern() : PatternNode(NodeKind::WildcardPattern) {}
};

struct NamedPattern : PatternNode {
  Identifier *name;
  Type *type_annotation;
  bool is_mutable = false;

  NamedPattern(Identifier *n, Type *type = nullptr, bool mutable_binding = false)
      : PatternNode(NodeKind::NamedPattern), name(n), type_annotation(type), is_mutable(mutable_binding) {}
};

} // namespace celestia::ast
