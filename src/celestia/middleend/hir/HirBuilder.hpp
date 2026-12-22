#pragma once

#include "celestia/frontend/ast/RootNode.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ModuleDeclaration.hpp"
#include "celestia/frontend/ast/declaration/VariableDeclaration.hpp"
#include "celestia/frontend/ast/expression/BinaryExpression.hpp"
#include "celestia/frontend/ast/expression/CallExpression.hpp"
#include "celestia/frontend/ast/expression/AssignmentExpression.hpp"
#include "celestia/frontend/ast/expression/WhileExpression.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/expression/BlockExpression.hpp"
#include "celestia/frontend/ast/expression/BoolLiteral.hpp"
#include "celestia/frontend/ast/expression/IdentifierExpression.hpp"
#include "celestia/frontend/ast/expression/IfExpression.hpp"
#include "celestia/frontend/ast/expression/NumberLiteral.hpp"
#include "celestia/frontend/ast/expression/StringLiteral.hpp"
#include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
#include "celestia/frontend/semantic/SemanticInfo.hpp"
#include "celestia/middleend/hir/HirNode.hpp"

#include <utility>

namespace celestia::hir {

// Converts checked AST into an AST-independent, typed/resolved tree.
// Unsupported syntax is represented as Unknown rather than retaining AST data.
class Builder {
public:
  explicit Builder(const semantic::SemanticInfo &info) : info_(info) {}

  Program build(const ast::RootNode *root) const {
    Program result;
    if (!root) return result;
    for (const auto *module : root->modules) {
      if (module) result.modules.push_back(build_module(module));
    }
    return result;
  }

private:
  const semantic::SemanticInfo &info_;

  Node base(const ast::Node *ast_node, Kind kind) const {
    Node result;
    result.kind = kind;
    if (!ast_node) return result;
    result.slice = ast_node->slice;
    result.symbol = info_.symbol(ast_node);
    result.type = info_.type(ast_node);
    result.scope = info_.scope(ast_node);
    result.module = info_.module(ast_node);
    return result;
  }

  Node build_module(const ast::ModuleDeclaration *module) const {
    Node result = base(module, Kind::Module);
    for (const auto *decl : module->declarations) {
      if (decl) result.children.push_back(build_node(decl));
    }
    return result;
  }

  Node build_node(const ast::Node *node) const {
    if (!node) return {};

    switch (node->kind) {
    case ast::NodeKind::FunctionDeclaration: {
      auto *fn = static_cast<const ast::FunctionDeclaration *>(node);
      Node result = base(fn, Kind::Function);
      for (auto *parameter : fn->parameters) {
        Node child = base(parameter, Kind::Parameter);
        if (parameter && parameter->kind == ast::NodeKind::NamedPattern) {
          const auto *named = static_cast<const ast::NamedPattern *>(parameter);
          if (named->name) child.text = named->name->get_str();
        }
        child.symbol = info_.symbol(parameter);
        child.type = info_.type(parameter);
        result.children.push_back(std::move(child));
      }
      if (fn->body) result.children.push_back(build_node(fn->body));
      return result;
    }
    case ast::NodeKind::VariableDeclaration: {
      auto *decl = static_cast<const ast::VariableDeclaration *>(node);
      Node result = base(decl, Kind::Variable);
      if (decl->pattern) {
        Node pattern = base(decl->pattern, Kind::Parameter);
        pattern.symbol = info_.symbol(decl->pattern);
        pattern.type = info_.type(decl->pattern);
        if (decl->pattern->kind == ast::NodeKind::NamedPattern) {
          auto *named = static_cast<const ast::NamedPattern *>(decl->pattern);
          if (named->name) pattern.text = named->name->get_str();
        }
        result.children.push_back(std::move(pattern));
      }
      if (decl->initializer) result.children.push_back(build_node(decl->initializer));
      return result;
    }
    case ast::NodeKind::BlockExpression: {
      auto *block = static_cast<const ast::BlockExpression *>(node);
      Node result = base(block, Kind::Block);
      for (auto *item : block->items) if (item) result.children.push_back(build_node(item));
      if (block->value) result.children.push_back(build_node(block->value));
      return result;
    }
    case ast::NodeKind::IdentifierExpression: {
      auto *id = static_cast<const ast::IdentifierExpressionNode *>(node);
      Node result = base(id, Kind::Identifier);
      if (id->name) result.text = id->name->get_str();
      return result;
    }
    case ast::NodeKind::NumberLiteral: {
      auto *literal = static_cast<const ast::NumberLiteral *>(node);
      Node result = base(literal, Kind::NumberLiteral);
      result.text = literal->value;
      return result;
    }
    case ast::NodeKind::StringLiteral: {
      auto *literal = static_cast<const ast::StringLiteral *>(node);
      Node result = base(literal, Kind::StringLiteral);
      result.text = literal->value;
      return result;
    }
    case ast::NodeKind::BooleanLiteral: {
      auto *literal = static_cast<const ast::BoolLiteral *>(node);
      Node result = base(literal, Kind::BooleanLiteral);
      result.boolean = literal->value;
      return result;
    }
    case ast::NodeKind::BinaryExpression: {
      auto *binary = static_cast<const ast::BinaryExpression *>(node);
      Node result = base(binary, Kind::Binary);
      result.text = std::to_string(static_cast<int>(binary->operation));
      if (binary->lhs) result.children.push_back(build_node(binary->lhs));
      if (binary->rhs) result.children.push_back(build_node(binary->rhs));
      return result;
    }
    case ast::NodeKind::IfExpression: {
      auto *conditional = static_cast<const ast::IfExpression *>(node);
      Node result = base(conditional, Kind::If);
      if (conditional->condition) result.children.push_back(build_node(conditional->condition));
      if (conditional->then_block) result.children.push_back(build_node(conditional->then_block));
      if (conditional->else_block) result.children.push_back(build_node(conditional->else_block));
      return result;
    }
    case ast::NodeKind::WhileExpression: {
      auto *loop = static_cast<const ast::WhileExpression *>(node);
      Node result = base(loop, Kind::While);
      if (loop->condition) result.children.push_back(build_node(loop->condition));
      if (loop->body) result.children.push_back(build_node(loop->body));
      return result;
    }
    case ast::NodeKind::Call: {
      auto *call = static_cast<const ast::CallExpressionNode *>(node);
      Node result = base(call, Kind::Call);
      if (call->callee) result.children.push_back(build_node(call->callee));
      for (auto *argument : call->arguments) if (argument) result.children.push_back(build_node(argument));
      return result;
    }
    case ast::NodeKind::Assignment: {
      auto *assignment = static_cast<const ast::AssignmentExpressionNode *>(node);
      Node result = base(assignment, Kind::Assignment);
      if (assignment->target) result.children.push_back(build_node(assignment->target));
      if (assignment->value) result.children.push_back(build_node(assignment->value));
      return result;
    }
    case ast::NodeKind::ReturnStatement: {
      auto *statement = static_cast<const ast::ReturnStatement *>(node);
      Node result = base(statement, Kind::Return);
      if (statement->value) result.children.push_back(build_node(statement->value));
      return result;
    }
    case ast::NodeKind::ExpressionStatement: {
      auto *statement = static_cast<const ast::ExpressionStatement *>(node);
      Node result = base(statement, Kind::ExpressionStatement);
      if (statement->expression) result.children.push_back(build_node(statement->expression));
      return result;
    }
    case ast::NodeKind::ModuleDeclaration:
      return build_module(static_cast<const ast::ModuleDeclaration *>(node));
    default:
      return base(node, Kind::Unknown);
    }
  }
};

} // namespace celestia::hir
