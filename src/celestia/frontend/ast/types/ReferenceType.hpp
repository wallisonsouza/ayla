#pragma once

#include "celestia/frontend/ast/types/Type.hpp"

namespace celestia::ast {

struct ReferenceType : Type {
  Type *target;
  bool is_mutable;

  std::string get_str() const override { return std::string(is_mutable ? "&mut " : "&") + target->get_str(); }

  ReferenceType(Type *target, bool is_mutable = false) : Type(NodeKind::ReferenceType), target(target), is_mutable(is_mutable) {}
};

} // namespace celestia::ast