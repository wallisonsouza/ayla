#pragma once
#include "celestia/frontend/ast/Node.hpp"
#include "celestia/frontend/ast/declaration/Declaration.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/names/Identifier.hpp"
#include <vector>

namespace celestia::ast {

struct EnumVariant : Node {

  Identifier *name;
  std::vector<Type *> payload;

  EnumVariant(Identifier *name, std::vector<Type *> args) : Node(NodeKind::EnumVariant), name(name), payload(std::move(args)) {}
};

struct EnumDeclaration : Declaration {

  Identifier *name;

  std::vector<GenericParameter *> generic_parameters;

  std::vector<EnumVariant *> variants;

  EnumDeclaration(Identifier *name, std::vector<GenericParameter *> generic_parameters, std::vector<EnumVariant *> variants)
      : Declaration(NodeKind::EnumDeclaration), name(name), generic_parameters(std::move(generic_parameters)), variants(std::move(variants)) {}
};

} // namespace celestia::ast