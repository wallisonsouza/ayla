#pragma once

#include "celestia/frontend/ast/RootNode.hpp"
#include "celestia/frontend/ast/declaration/CapabilityDeclaration.hpp"
#include "celestia/frontend/ast/declaration/EnumDeclaration.hpp"
#include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ImplementationDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ImportDeclaration.hpp"
#include "celestia/frontend/ast/declaration/ModuleDeclaration.hpp"
#include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
#include "celestia/frontend/ast/declaration/TypeDeclaration.hpp"
#include "celestia/frontend/ast/declaration/VariableDeclaration.hpp"
#include "celestia/frontend/ast/expression/ArrayLiteral.hpp"
#include "celestia/frontend/ast/expression/AssignmentExpression.hpp"
#include "celestia/frontend/ast/expression/BinaryExpression.hpp"
#include "celestia/frontend/ast/expression/BlockExpression.hpp"
#include "celestia/frontend/ast/expression/BoolLiteral.hpp"
#include "celestia/frontend/ast/expression/CallExpression.hpp"
#include "celestia/frontend/ast/expression/IdentifierExpression.hpp"
#include "celestia/frontend/ast/expression/IfExpression.hpp"
#include "celestia/frontend/ast/expression/IndexAcessExpression.hpp"
#include "celestia/frontend/ast/expression/MatchExpression.hpp"
#include "celestia/frontend/ast/expression/MemberAccessExpression.hpp"
#include "celestia/frontend/ast/expression/NullLiteral.hpp"
#include "celestia/frontend/ast/expression/NumberLiteral.hpp"
#include "celestia/frontend/ast/expression/ObjectLiteral.hpp"
#include "celestia/frontend/ast/expression/StringLiteral.hpp"
#include "celestia/frontend/ast/expression/StructLiteral.hpp"
#include "celestia/frontend/ast/expression/UnaryExpression.hpp"
#include "celestia/frontend/ast/expression/WhileExpression.hpp"
#include "celestia/frontend/ast/names/Generic.hpp"
#include "celestia/frontend/ast/names/Name.hpp"
#include "celestia/frontend/ast/names/Qualified.hpp"
#include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/ast/types/FunctionType.hpp"
#include "celestia/frontend/ast/types/GenericType.hpp"
#include "celestia/frontend/ast/types/NamedType.hpp"
#include "celestia/frontend/semantic/SemanticInfo.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <type_traits>
#include <utility>

namespace celestia::hir {

// Builds a self-contained HIR snapshot. No AST pointers are retained.
class Builder {
public:
  explicit Builder(const semantic::SemanticInfo &semantic_info) : semantic_info_(semantic_info) {}

  HIR build(const ast::RootNode *root) {
    HIR result;
    hir_ = &result;

    if (root) {
      for (const auto *module : root->modules) {
        if (module) result.root_modules.push_back(build_declaration(module));
      }
    }

    hir_ = nullptr;
    return result;
  }

private:
  const semantic::SemanticInfo &semantic_info_;
  HIR *hir_ = nullptr;

  NodeInfo node_info(const ast::Node *node) const {
    if (!node) return {};
    return NodeInfo{.slice = node->slice, .symbol = semantic_info_.symbol(node), .type = semantic_info_.type(node), .scope = semantic::ScopeId::invalid(), .module = semantic_info_.module(node)};
  }

  Name build_name(const ast::NameNode *node) const {
    if (!node) return {};
    return Name{node_info(node), node->get_str()};
  }

  std::vector<Modifier> build_modifiers(const ast::Declaration *node) const {
    std::vector<Modifier> result;
    if (!node) return result;
    for (const auto *prefix : node->prefixes) {
      if (!prefix) continue;
      switch (prefix->kind) {
      case ast::PrefixKind::Mut: result.push_back(Modifier::Mutable); break;
      case ast::PrefixKind::Static: result.push_back(Modifier::Static); break;
      case ast::PrefixKind::Extern: result.push_back(Modifier::Extern); break;
      case ast::PrefixKind::Export: result.push_back(Modifier::Export); break;
      }
    }
    return result;
  }

  std::vector<GenericParameter> build_generic_parameters(const std::vector<ast::GenericParameter *> &parameters) {
    std::vector<GenericParameter> result;
    result.reserve(parameters.size());
    for (const auto *parameter : parameters) {
      if (!parameter) continue;
      GenericParameter generic;
      generic.info = node_info(parameter);
      generic.name = build_name(parameter->name);
      for (const auto *constraint : parameter->constraints) {
        if (constraint) generic.constraints.push_back(build_type(constraint));
      }
      result.push_back(std::move(generic));
    }
    return result;
  }

  TypeExprId build_type(const ast::Type *node) {
    if (!node) return TypeExprId::invalid();

    switch (node->kind) {
    case ast::NodeKind::NamedType: {
      const auto *type = static_cast<const ast::NamedType *>(node);
      return hir_->types.add(NamedType{node_info(type), build_name(type->name)});
    }
    case ast::NodeKind::GenericType: {
      const auto *type = static_cast<const ast::GenericType *>(node);
      GenericType result{node_info(type), build_name(type->name), {}};
      for (const auto *argument : type->arguments) {
        if (argument) result.arguments.push_back(build_type(argument));
      }
      return hir_->types.add(std::move(result));
    }
    case ast::NodeKind::FunctionType: {
      const auto *type = static_cast<const ast::FunctionType *>(node);
      FunctionType result{node_info(type), {}, build_type(type->return_type)};
      for (const auto *parameter : type->parameters) {
        if (parameter) result.parameters.push_back(build_type(parameter));
      }
      return hir_->types.add(std::move(result));
    }
    default: return TypeExprId::invalid();
    }
  }

  PatternId build_pattern(const ast::PatternNode *node) {
    if (!node) return PatternId::invalid();

    switch (node->kind) {
    case ast::NodeKind::NamedPattern: {
      const auto *pattern = static_cast<const ast::NamedPattern *>(node);
      return hir_->patterns.add(NamedPattern{node_info(pattern), build_name(pattern->name), build_type(pattern->type_annotation)});
    }
    case ast::NodeKind::EnumVariantPattern: {
      const auto *pattern = static_cast<const ast::EnumVariantPattern *>(node);
      EnumVariantPattern result{node_info(pattern), build_name(pattern->name), {}};
      for (const auto *argument : pattern->arguments) {
        if (argument) result.arguments.push_back(build_pattern(argument));
      }
      return hir_->patterns.add(std::move(result));
    }
    case ast::NodeKind::WildcardPattern: return hir_->patterns.add(WildcardPattern{node_info(node)});
    default: return PatternId::invalid();
    }
  }

  ExprId build_expression(const ast::Expression *node) {
    if (!node) return ExprId::invalid();

    switch (node->kind) {
    case ast::NodeKind::NumberLiteral: {
      const auto *literal = static_cast<const ast::NumberLiteral *>(node);
      return hir_->expressions.add(NumberLiteral{node_info(literal), literal->value});
    }
    case ast::NodeKind::StringLiteral: {
      const auto *literal = static_cast<const ast::StringLiteral *>(node);
      return hir_->expressions.add(StringLiteral{node_info(literal), literal->value});
    }
    case ast::NodeKind::BooleanLiteral: {
      const auto *literal = static_cast<const ast::BoolLiteral *>(node);
      return hir_->expressions.add(BooleanLiteral{node_info(literal), literal->value});
    }
    case ast::NodeKind::NullLiteral: return hir_->expressions.add(NullLiteral{node_info(node)});
    case ast::NodeKind::IdentifierExpression: {
      const auto *expression = static_cast<const ast::IdentifierExpressionNode *>(node);
      return hir_->expressions.add(IdentifierExpression{node_info(expression), build_name(expression->name)});
    }
    case ast::NodeKind::BinaryExpression: {
      const auto *expression = static_cast<const ast::BinaryExpression *>(node);
      return hir_->expressions.add(BinaryExpression{node_info(expression), expression->operation, build_expression(expression->lhs), build_expression(expression->rhs)});
    }
    case ast::NodeKind::UnaryExpression: {
      const auto *expression = static_cast<const ast::UnaryExpressionNode *>(node);
      return hir_->expressions.add(UnaryExpression{node_info(expression), expression->op, build_expression(expression->operand)});
    }
    case ast::NodeKind::Call: {
      const auto *expression = static_cast<const ast::CallExpressionNode *>(node);
      CallExpression result{node_info(expression), build_expression(expression->callee), {}, {}};
      for (const auto *argument : expression->generic_arguments) {
        if (argument) result.generic_arguments.push_back(build_type(argument));
      }
      for (const auto *argument : expression->arguments) {
        if (argument) result.arguments.push_back(build_expression(argument));
      }
      return hir_->expressions.add(std::move(result));
    }
    case ast::NodeKind::Assignment: {
      const auto *expression = static_cast<const ast::AssignmentExpressionNode *>(node);
      return hir_->expressions.add(AssignmentExpression{node_info(expression), build_expression(expression->target), build_expression(expression->value)});
    }
    case ast::NodeKind::MemberAccess: {
      const auto *expression = static_cast<const ast::MemberAccessExpressionNode *>(node);
      return hir_->expressions.add(MemberAccessExpression{node_info(expression), build_expression(expression->base), build_name(expression->member)});
    }
    case ast::NodeKind::IndexAccess: {
      const auto *expression = static_cast<const ast::IndexAccessExpressionNode *>(node);
      return hir_->expressions.add(IndexAccessExpression{node_info(expression), build_expression(expression->base), build_expression(expression->index)});
    }
    case ast::NodeKind::IfExpression: {
      const auto *expression = static_cast<const ast::IfExpression *>(node);
      return hir_->expressions.add(IfExpression{node_info(expression), build_expression(expression->condition), build_expression(expression->then_block), build_expression(expression->else_block)});
    }
    case ast::NodeKind::WhileExpression: {
      const auto *expression = static_cast<const ast::WhileExpression *>(node);
      return hir_->expressions.add(WhileExpression{node_info(expression), build_expression(expression->condition), build_expression(expression->body)});
    }
    case ast::NodeKind::BlockExpression: {
      const auto *block = static_cast<const ast::BlockExpression *>(node);
      BlockExpression result{node_info(block), {}, build_expression(block->value)};
      for (const auto *item : block->items) {
        if (!item) continue;
        switch (item->kind) {
        case ast::NodeKind::VariableDeclaration:
        case ast::NodeKind::FunctionDeclaration:
        case ast::NodeKind::StructDeclaration:
        case ast::NodeKind::EnumDeclaration:
        case ast::NodeKind::CapabilityDeclaration:
        case ast::NodeKind::ImplementationDeclaration:
        case ast::NodeKind::ImportDeclaration:
        case ast::NodeKind::ModuleDeclaration:
        case ast::NodeKind::ModuleInitDeclaration:
        case ast::NodeKind::TypeDeclaration: result.items.push_back(BlockItem{build_declaration(static_cast<const ast::Declaration *>(item))}); break;
        case ast::NodeKind::ReturnStatement:
        case ast::NodeKind::ExpressionStatement: result.items.push_back(BlockItem{build_statement(item)}); break;
        default:
          if (auto *expression = dynamic_cast<const ast::Expression *>(item)) { result.items.push_back(BlockItem{build_expression(expression)}); }
          break;
        }
      }
      return hir_->expressions.add(std::move(result));
    }
    case ast::NodeKind::ArrayLiteral: {
      const auto *literal = static_cast<const ast::ArrayLiteral *>(node);
      ArrayLiteral result{node_info(literal), {}};
      for (const auto *element : literal->elements) {
        if (element) result.elements.push_back(build_expression(element));
      }
      return hir_->expressions.add(std::move(result));
    }
    case ast::NodeKind::ObjectLiteral: {
      const auto *literal = static_cast<const ast::ObjectLiteral *>(node);
      ObjectLiteral result{node_info(literal), {}};
      for (const auto *field : literal->fields) {
        if (field) result.fields.push_back(ObjectLiteralField{node_info(field), build_expression(field->key), build_expression(field->value)});
      }
      return hir_->expressions.add(std::move(result));
    }
    case ast::NodeKind::StructLiteral: {
      const auto *literal = static_cast<const ast::StructLiteral *>(node);
      StructLiteral result{node_info(literal), build_type(literal->type), {}};
      for (const auto *field : literal->fields) {
        if (field) result.fields.push_back(StructLiteralField{node_info(field), build_name(field->name), build_expression(field->value)});
      }
      return hir_->expressions.add(std::move(result));
    }
    case ast::NodeKind::MatchExpression: {
      const auto *expression = static_cast<const ast::MatchExpression *>(node);
      MatchExpression result{node_info(expression), build_expression(expression->value), {}};
      for (const auto *arm : expression->arms) {
        if (arm) result.arms.push_back(MatchArm{node_info(arm), build_pattern(arm->pattern), build_expression(arm->body)});
      }
      return hir_->expressions.add(std::move(result));
    }
    default: return ExprId::invalid();
    }
  }

  StmtId build_statement(const ast::Node *node) {
    if (!node) return StmtId::invalid();
    switch (node->kind) {
    case ast::NodeKind::ExpressionStatement: {
      const auto *statement = static_cast<const ast::ExpressionStatement *>(node);
      return hir_->statements.add(ExpressionStatement{node_info(statement), build_expression(statement->expression)});
    }
    case ast::NodeKind::ReturnStatement: {
      const auto *statement = static_cast<const ast::ReturnStatement *>(node);
      return hir_->statements.add(ReturnStatement{node_info(statement), build_expression(statement->value)});
    }
    default: return StmtId::invalid();
    }
  }

  DeclId build_declaration(const ast::Declaration *node) {
    if (!node) return DeclId::invalid();
    const auto modifiers = build_modifiers(node);

    switch (node->kind) {
    case ast::NodeKind::ModuleDeclaration: {
      const auto *declaration = static_cast<const ast::ModuleDeclaration *>(node);
      ModuleDeclaration result{node_info(declaration), build_name(declaration->name), {}, modifiers};
      for (const auto *member : declaration->declarations) {
        if (member) result.declarations.push_back(build_declaration(member));
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::FunctionDeclaration: {
      const auto *declaration = static_cast<const ast::FunctionDeclaration *>(node);
      FunctionDeclaration result{node_info(declaration),
                                 build_name(declaration->name),
                                 build_generic_parameters(declaration->name ? declaration->name->parameters : std::vector<ast::GenericParameter *>{}),
                                 {},
                                 build_type(declaration->return_type),
                                 build_expression(declaration->body),
                                 modifiers};
      for (const auto *parameter : declaration->parameters) {
        if (parameter) result.parameters.push_back(build_pattern(parameter));
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::VariableDeclaration: {
      const auto *declaration = static_cast<const ast::VariableDeclaration *>(node);
      return hir_->declarations.add(VariableDeclaration{node_info(declaration), build_pattern(declaration->pattern), build_expression(declaration->initializer), modifiers});
    }
    case ast::NodeKind::StructDeclaration: {
      const auto *declaration = static_cast<const ast::StructDeclaration *>(node);
      StructDeclaration result{node_info(declaration),
                               build_name(declaration->name),
                               build_generic_parameters(declaration->name ? declaration->name->parameters : std::vector<ast::GenericParameter *>{}),
                               {},
                               {},
                               modifiers};
      for (const auto *composition : declaration->compositions) {
        if (composition) result.compositions.push_back(build_type(composition));
      }
      for (const auto *field : declaration->fields) {
        if (field) result.fields.push_back(StructField{node_info(field), build_name(field->name), build_type(field->type)});
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::EnumDeclaration: {
      const auto *declaration = static_cast<const ast::EnumDeclaration *>(node);
      EnumDeclaration result{
          node_info(declaration), build_name(declaration->name), build_generic_parameters(declaration->name ? declaration->name->parameters : std::vector<ast::GenericParameter *>{}), {}, modifiers};
      for (const auto *variant : declaration->variants) {
        if (!variant) continue;
        EnumVariant item{node_info(variant), build_name(variant->name), {}};
        for (const auto *payload_type : variant->payload) {
          if (payload_type) item.payload.push_back(build_type(payload_type));
        }
        result.variants.push_back(std::move(item));
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::CapabilityDeclaration: {
      const auto *declaration = static_cast<const ast::CapabilityDeclaration *>(node);
      CapabilityDeclaration result{
          node_info(declaration), build_name(declaration->name), build_generic_parameters(declaration->name ? declaration->name->parameters : std::vector<ast::GenericParameter *>{}), {}, modifiers};
      for (const auto *member : declaration->members) {
        if (member) result.members.push_back(build_declaration(member));
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::ImplementationDeclaration: {
      const auto *declaration = static_cast<const ast::ImplDeclaration *>(node);
      ImplementationDeclaration result{
          node_info(declaration), build_generic_parameters(declaration->generic_parameters), build_type(declaration->target), build_type(declaration->capability), {}, modifiers};
      for (const auto *member : declaration->members) {
        if (member) result.members.push_back(build_declaration(member));
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::ImportDeclaration: {
      const auto *declaration = static_cast<const ast::ImportDeclaration *>(node);
      ImportDeclaration result{node_info(declaration), build_name(declaration->name), {}, {}, false, false, modifiers};
      if (declaration->path) {
        result.path = *declaration->path;
        result.has_path = true;
      }
      if (declaration->alias) {
        result.alias = *declaration->alias;
        result.has_alias = true;
      }
      return hir_->declarations.add(std::move(result));
    }
    case ast::NodeKind::ModuleInitDeclaration: {
      const auto *declaration = static_cast<const ast::ModuleInitDeclaration *>(node);
      return hir_->declarations.add(ModuleInitDeclaration{node_info(declaration), build_expression(declaration->body)});
    }
    case ast::NodeKind::TypeDeclaration: {
      const auto *declaration = static_cast<const ast::TypeDeclaration *>(node);
      return hir_->declarations.add(TypeDeclaration{node_info(declaration), build_name(declaration->name),
                                                    build_generic_parameters(declaration->name ? declaration->name->parameters : std::vector<ast::GenericParameter *>{}), modifiers});
    }
    default: return DeclId::invalid();
    }
  }
};

} // namespace celestia::hir
