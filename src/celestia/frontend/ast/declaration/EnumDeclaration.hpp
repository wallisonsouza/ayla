#pragma once
#include "celestia/frontend/ast/Node.hpp"
#include "celestia/frontend/ast/declaration/Declaration.hpp"
#include "celestia/frontend/ast/expression/Expression.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/names/Identifier.hpp"
#include "celestia/frontend/ast/names/Qualified.hpp"
#include <vector>

namespace celestia::ast {

struct EnumVariantDeclaration : Node {

  Identifier *name;
  std::vector<Type *> payload;

  EnumVariantDeclaration(Identifier *name, std::vector<Type *> args) : Node(NodeKind::EnumVariantDeclaration), name(name), payload(std::move(args)) {}
};

struct EnumDeclaration : Declaration {

  GenericName *name;
  std::vector<EnumVariantDeclaration *> variants;

  EnumDeclaration(GenericName *name, std::vector<EnumVariantDeclaration *> variants) : Declaration(NodeKind::EnumDeclaration), name(name), variants(std::move(variants)) {}
};

struct GenericApplicationExpressionNode : Expression {
  Expression *expression;
  std::vector<Type *> arguments;

  GenericApplicationExpressionNode(Expression *expression, std::vector<Type *> arguments) : Expression(NodeKind::GenericApplication), expression(expression), arguments(std::move(arguments)) {}
};
} // namespace celestia::ast