#pragma once

#include "Declaration.hpp"
#include "celestia/frontend/ast/ASTFwd.hpp"
#include "celestia/frontend/ast/types/Type.hpp"
#include <vector>

namespace celestia::ast {

struct ImplDeclaration : Declaration {

  std::vector<GenericParameter *> generic_parameters;

  Type *target;

  Type *capability;

  std::vector<FunctionDeclaration *> members;

  ImplDeclaration(std::vector<GenericParameter *> generic_parameters, Type *target, Type *capability, std::vector<FunctionDeclaration *> members)
      : Declaration(NodeKind::ImplementationDeclaration), generic_parameters(std::move(generic_parameters)), target(target), capability(capability), members(std::move(members)) {}
};

} // namespace celestia::ast