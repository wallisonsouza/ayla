#pragma once

#include "Declaration.hpp"

#include "celestia/frontend/ast/names/Generic.hpp"
namespace celestia::ast {

struct TypeDeclaration : Declaration {

  GenericName *name;

  TypeDeclaration(GenericName *name)

      : Declaration(NodeKind::TypeDeclaration), name(name) {}
};

} // namespace celestia::ast
