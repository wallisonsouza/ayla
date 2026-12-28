#pragma once

#include "celestia/frontend/ast/names/Name.hpp"
#include "celestia/frontend/ast/types/Type.hpp"
#include <vector>

namespace celestia::ast {

struct GenericType : Type {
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

  GenericType(NameNode *name, std::vector<Type *> arguments) : Type(NodeKind::GenericType), name(name), arguments(std::move(arguments)) {}
};

} // namespace celestia::ast