#pragma once

#include "Declaration.hpp"

#include "celestia/frontend/ast/names/Generic.hpp"
namespace celestia::ast {

struct TypeDeclaration : Declaration {

  Identifier *name;

  std::vector<GenericParameter *> generic_parameters;

  TypeDeclaration(Identifier *name, std::vector<GenericParameter *> generic_parameters)

      : Declaration(NodeKind::TypeDeclaration), name(name), generic_parameters(std::move(generic_parameters)) {}
};

} // namespace celestia::ast
