#pragma once

#include "celestia/frontend/ast/Node.hpp"
#include "celestia/frontend/ast/declaration/ModuleDeclaration.hpp"

#include <vector>

namespace celestia::ast {

class RootNode : public Node {
public:
  std::vector<ModuleDeclaration *> modules;

  RootNode() : Node(NodeKind::Root) {};
};

} // namespace celestia::ast