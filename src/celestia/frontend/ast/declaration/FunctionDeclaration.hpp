#pragma once

#include "Declaration.hpp"

#include "celestia/frontend/ast/expression/BlockExpression.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/patterns/PatternNode.hpp"
#include "celestia/frontend/ast/types/Type.hpp"

#include <utility>
#include <vector>

namespace celestia::ast {

struct FunctionDeclaration : Declaration {

  Identifier *name;

  std::vector<GenericParameter *> generic_parameters;

  std::vector<PatternNode *> parameters;

  Type *return_type;

  BlockExpression *body;

  FunctionDeclaration(Identifier *name = nullptr,
                      std::vector<GenericParameter *> generic_parameters = {},
                      std::vector<PatternNode *> parameters = {},
                      Type *return_type = nullptr,
                      BlockExpression *body = nullptr)

      : Declaration(NodeKind::FunctionDeclaration), name(name), generic_parameters(std::move(generic_parameters)), parameters(std::move(parameters)), return_type(return_type), body(body) {}
};
} // namespace celestia::ast