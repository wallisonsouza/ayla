#pragma once

#include "celestia/frontend/ast/types/Type.hpp"

#include <string>
#include <utility>
#include <vector>

namespace celestia::ast {

struct FunctionType : public Type {
  std::vector<Type *> parameters;
  Type *return_type;

  std::string get_str() const override {
    std::string result = "(";

    for (size_t i = 0; i < parameters.size(); ++i) {
      if (i > 0) result += ", ";

      result += parameters[i]->get_str();
    }

    result += ") -> ";

    result += return_type ? return_type->get_str() : "void";

    return result;
  }

  FunctionType(std::vector<Type *> parameters, Type *return_type) : Type(NodeKind::FunctionType), parameters(std::move(parameters)), return_type(return_type) {}
};

} // namespace celestia::ast