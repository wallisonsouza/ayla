#pragma once

#include "celestia/frontend/ast/names/Name.hpp"
#include "celestia/frontend/ast/types/Type.hpp"

#include <string>

namespace celestia::ast {

struct NamedType : Type {
  NameNode *name;

  std::string get_str() const override { return name->get_str(); }

  explicit NamedType(NameNode *name) : Type(NodeKind::NamedType), name(name) {}
};

} // namespace celestia::ast