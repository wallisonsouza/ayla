#pragma once

#include "PatternNode.hpp"
#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/names/Identifier.hpp"
#include "celestia/frontend/ast/types/Type.hpp"
#include <vector>

namespace celestia::ast {

struct SelfPattern : PatternNode {
  bool by_reference = false;
  bool mutable_receiver = false;

  explicit SelfPattern(bool by_reference = false, bool mutable_receiver = false)
      : PatternNode(NodeKind::SelfPattern),
        by_reference(by_reference),
        mutable_receiver(mutable_receiver) {}
};

struct EnumVariantPattern : PatternNode {
  Path *name;
  std::vector<PatternNode *> arguments;

  EnumVariantPattern(Path *name, std::vector<PatternNode *> arguments) : PatternNode(NodeKind::EnumVariantPattern), name(name), arguments(std::move(arguments)) {}
};

// struct LiteralPattern : PatternNode {
//   Expression *value;

//   LiteralPattern(Expression *value) : PatternNode(NodeKind::LiteralPattern), value(value) {}
// };

// struct TuplePattern : PatternNode {
//   std::vector<PatternNode *> elements;
// };

struct WildcardPattern : PatternNode {
  WildcardPattern() : PatternNode(NodeKind::WildcardPattern) {}
};

struct NamedPattern : PatternNode {
  Identifier *name;
  Type *type_annotation;

  NamedPattern(Identifier *n, Type *type = nullptr) : PatternNode(NodeKind::NamedPattern), name(n), type_annotation(type) {}
};

} // namespace celestia::ast