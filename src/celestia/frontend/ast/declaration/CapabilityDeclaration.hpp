#pragma once

#include "Declaration.hpp"

#include "celestia/frontend/ast/names/Generic.hpp"

#include <utility>
#include <vector>

namespace celestia::ast {

struct CapabilityDeclaration : Declaration {

  GenericName *name;

  std::vector<Declaration *> members;

  CapabilityDeclaration(GenericName *name, std::vector<Declaration *> members)

      : Declaration(NodeKind::CapabilityDeclaration), name(name), members(std::move(members)) {}
};

} // namespace celestia::ast