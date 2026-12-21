#pragma once

#include "celestia/frontend/ast/Node.hpp"
#include "celestia/frontend/ast/NodeKind.hpp"

namespace celestia::ast {

struct PatternNode : Node {
  explicit PatternNode(NodeKind kind = NodeKind::Pattern) : Node(kind) {}
};

} // namespace celestia::ast