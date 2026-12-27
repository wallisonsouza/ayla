#pragma once

#include "Declaration.hpp"

#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/names/Identifier.hpp"
#include "celestia/frontend/ast/types/Type.hpp"

#include <utility>
#include <vector>

namespace celestia::ast {

struct FieldDeclaration : Declaration {

  Identifier *name;
  Type *type;

  FieldDeclaration(Identifier *name, Type *type) : Declaration(NodeKind::FieldDeclaration), name(name), type(type) {}
};

struct StructDeclaration : Declaration {

  Identifier *name;

  std::vector<GenericParameter *> generic_parameters;

  std::vector<Type *> compositions;

  std::vector<FieldDeclaration *> fields;

  StructDeclaration(Identifier *name, std::vector<GenericParameter *> generic_parameters, std::vector<Type *> compositions, std::vector<FieldDeclaration *> fields)

      : Declaration(NodeKind::StructDeclaration), name(name), generic_parameters(std::move(generic_parameters)), compositions(std::move(compositions)), fields(std::move(fields)) {}
};

} // namespace celestia::ast