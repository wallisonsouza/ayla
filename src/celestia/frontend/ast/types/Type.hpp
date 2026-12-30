#pragma once

#include "celestia/frontend/ast/Node.hpp"
#include <string>

namespace celestia::ast {

class Type : public Node {
public:
  explicit Type(NodeKind kind) : Node(kind) {}

  virtual std::string get_str() const = 0;
};

} // namespace celestia::ast