#pragma once

#include "celestia/frontend/ast/names/Identifier.hpp"
#include "celestia/frontend/ast/names/Name.hpp"
#include <string>
#include <vector>

namespace celestia::ast {

struct Path : NameNode {

  std::vector<Identifier *> segments;

  std::string get_str() const override {
    std::string key;

    for (size_t i = 0; i < segments.size(); i++) {
      if (i > 0) key += "::";

      key += segments[i]->str;
    }

    return key;
  }

  Path(std::vector<Identifier *> parts) : NameNode(NodeKind::Path), segments(std::move(parts)) {}
};

} // namespace celestia::ast