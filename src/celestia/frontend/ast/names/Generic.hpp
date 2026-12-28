

#pragma once

#include "celestia/frontend/ast/names/Identifier.hpp"
#include "celestia/frontend/ast/names/Name.hpp"
#include "celestia/frontend/ast/types/Type.hpp"
#include <vector>

namespace celestia::ast {

class GenericParameter : public Node {
public:
  Identifier *name;
  std::vector<Type *> constraints;

  GenericParameter(Identifier *name, std::vector<Type *> constraints) : Node(NodeKind::GenericParameter), name(name), constraints(std::move(constraints)) {}
};

struct GenericName : NameNode {
  NameNode *name;
  std::vector<Type *> arguments;

  std::string get_str() const override {
    std::string result = name->get_str();

    if (!arguments.empty()) {
      result += "<";

      for (size_t i = 0; i < arguments.size(); ++i) {
        if (i > 0) result += ", ";

        result += arguments[i]->get_str();
      }

      result += ">";
    }

    return result;
  }

  GenericName(NameNode *name, std::vector<Type *> arguments = {}) : NameNode(NodeKind::GenericName), name(name), arguments(std::move(arguments)) {}
};

} // namespace celestia::ast