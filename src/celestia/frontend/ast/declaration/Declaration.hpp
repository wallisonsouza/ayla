#pragma once

#include "DeclarationPrefix.hpp"
#include "celestia/frontend/ast/Node.hpp"
#include <vector>

namespace celestia::ast {

struct BlockItem : Node {
  using Node::Node;
};

struct Declaration : BlockItem {

  std::vector<DeclarationPrefix *> prefixes;

  explicit Declaration(NodeKind k) : BlockItem(k) {}
};

} // namespace celestia::ast