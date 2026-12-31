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
#include "celestia/frontend/ast/expression/GenericApplicationExpression.hpp"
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
#include "celestia/frontend/ast/names/Path.hpp"
#include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
#include "celestia/frontend/ast/statements/ExpressionStatementNode.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"
#include "celestia/frontend/ast/types/FunctionType.hpp"
#include "celestia/frontend/ast/types/GenericType.hpp"
#include "celestia/frontend/ast/types/NamedType.hpp"
#include "celestia/frontend/ast/types/ReferenceType.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/middleend/hir/HirNode.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <utility>
#include <vector>

namespace celestia::hir {

// Builds a self-contained HIR snapshot. No AST pointers are retained.
// Semantic fields are initialized as invalid and filled by later passes.
class Builder {
public:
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
  HIR *hir_ = nullptr;

  NodeInfo node_info(const ast::Node *node) const {
    if (!node) return {};
    return NodeInfo{.slice = node->slice};
  }

  Name build_name(const ast::NameNode *node) const {
    if (!node) return {};
    return Name{.info = node_info(node), .text = node->get_str()};
  }

  Path build_path(const ast::NameNode *node) const {
    if (!node) return {};

    Path result{
        .info = node_info(node),
    };

    if (node->kind == ast::NodeKind::GenericName) {
      const auto *generic = static_cast<const ast::GenericName *>(node);
      return build_path(generic->name);
    }

    if (node->kind == ast::NodeKind::Identifier) {
      result.segments.push_back(build_name(node));
      return result;
    }

    if (node->kind == ast::NodeKind::Path) {
      const auto *path = static_cast<const ast::Path *>(node);

      for (const auto *segment : path->segments) {
        if (segment) { result.segments.push_back(build_name(segment)); }
      }

      return result;
    }

    // Fallback para nomes simples.
    result.segments.push_back(build_name(node));
    return result;
  }

  Name build_declaration_name(const ast::NameNode *node) const {
    if (!node) return {};
    if (node->kind == ast::NodeKind::GenericName) {
      const auto *generic = static_cast<const ast::GenericName *>(node);
      return build_name(generic->name);
    }
    return build_name(node);
  }

  Modifiers build_modifiers(const ast::Declaration *node) const {
    Modifiers result;
    if (!node) return result;

    for (const auto *prefix : node->prefixes) {
      if (!prefix) continue;

      switch (prefix->kind) {
      case ast::PrefixKind::Mut: result.add(Modifier::Mutable, prefix->slice); break;
      case ast::PrefixKind::Static: result.add(Modifier::Static, prefix->slice); break;
      case ast::PrefixKind::Extern: result.add(Modifier::Extern, prefix->slice); break;
      case ast::PrefixKind::Export: result.add(Modifier::Export, prefix->slice); break;
      }
    }

    return result;
  }

  std::vector<GenericParameter> build_generic_parameters(const std::vector<ast::GenericParameter *> &parameters) {
    std::vector<GenericParameter> result;
    result.reserve(parameters.size());

    for (const auto *parameter : parameters) {
      if (!parameter) continue;

      GenericParameter generic{
          .info = node_info(parameter),
          .name = build_name(parameter->name),
      };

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
      return hir_->types.add(NamedType{
          .info = node_info(type),
          .path = build_path(type->name),
      });
    }

    case ast::NodeKind::GenericType: {
      const auto *type = static_cast<const ast::GenericType *>(node);
      GenericType result{
          .info = node_info(type),
          .path = build_path(type->name),
      };

      for (const auto *argument : type->arguments) {
        if (argument) result.arguments.push_back(build_type(argument));
      }

      return hir_->types.add(std::move(result));
    }

    case ast::NodeKind::ReferenceType: {
      const auto *type = static_cast<const ast::ReferenceType *>(node);

      // References are represented in semantic HIR using the builtin ref<T>
      // constructor. This keeps reference types in the canonical type model
      // instead of dropping them during AST -> HIR conversion.
      GenericType result{
          .info = node_info(type),
          .path = Path{
              .info = node_info(type),
              .segments = {Name{.info = node_info(type), .text = "ref"}},
          },
      };
      result.arguments.push_back(build_type(type->target));
      return hir_->types.add(std::move(result));
    }

    case ast::NodeKind::FunctionType: {
      const auto *type = static_cast<const ast::FunctionType *>(node);
      FunctionType result{
          .info = node_info(type),
          .return_type = build_type(type->return_type),
      };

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
      return hir_->patterns.add(NamedPattern{
          .info = node_info(pattern),
          .name = build_name(pattern->name),
          .annotation = build_type(pattern->type_annotation),
      });
    }

    case ast::NodeKind::EnumVariantPattern: {
      const auto *pattern = static_cast<const ast::EnumVariantPattern *>(node);
      EnumVariantPattern result{
          .info = node_info(pattern),
          .path = build_path(pattern->name),
      };

      for (const auto *argument : pattern->arguments) {
        if (argument) result.arguments.push_back(build_pattern(argument));
      }

      return hir_->patterns.add(std::move(result));
    }

    case ast::NodeKind::WildcardPattern: return hir_->patterns.add(WildcardPattern{.info = node_info(node)});

    case ast::NodeKind::SelfPattern: {
      const auto *pattern = static_cast<const ast::SelfPattern *>(node);
      return hir_->patterns.add(SelfPattern{
          .info = node_info(pattern),
          .by_reference = pattern->by_reference,
          .mutable_receiver = pattern->mutable_receiver,
      });
    }

    default: return PatternId::invalid();
    }
  }

  ExprId build_expression(const ast::Expression *node) {
    if (!node) return ExprId::invalid();

    switch (node->kind) {
    case ast::NodeKind::NumberLiteral: {
      const auto *literal = static_cast<const ast::NumberLiteral *>(node);
      return hir_->expressions.add(NumberLiteral{
          .info = node_info(literal),
          .value = literal->value,
      });
    }

    case ast::NodeKind::StringLiteral: {
      const auto *literal = static_cast<const ast::StringLiteral *>(node);
      return hir_->expressions.add(StringLiteral{
          .info = node_info(literal),
          .value = literal->value,
      });
    }

    case ast::NodeKind::BooleanLiteral: {
      const auto *literal = static_cast<const ast::BoolLiteral *>(node);
      return hir_->expressions.add(BooleanLiteral{
          .info = node_info(literal),
          .value = literal->value,
      });
    }

    case ast::NodeKind::NullLiteral: return hir_->expressions.add(NullLiteral{.info = node_info(node)});

    case ast::NodeKind::IdentifierExpression: {
      const auto *expression = static_cast<const ast::IdentifierExpressionNode *>(node);
      return hir_->expressions.add(IdentifierExpression{
          .info = node_info(expression),
          .path = build_path(expression->name),
      });
    }

    case ast::NodeKind::BinaryExpression: {
      const auto *expression = static_cast<const ast::BinaryExpression *>(node);
      return hir_->expressions.add(BinaryExpression{
          .info = node_info(expression),
          .operation = expression->operation,
          .lhs = build_expression(expression->lhs),
          .rhs = build_expression(expression->rhs),
      });
    }

    case ast::NodeKind::UnaryExpression: {
      const auto *expression = static_cast<const ast::UnaryExpressionNode *>(node);
      return hir_->expressions.add(UnaryExpression{
          .info = node_info(expression),
          .operation = expression->op,
          .operand = build_expression(expression->operand),
      });
    }

    case ast::NodeKind::GenericApplication: {
      const auto *expression = static_cast<const ast::GenericApplicationExpressionNode *>(node);

      GenericApplicationExpression result{
          .info = node_info(expression),
          .expression = build_expression(expression->expression),
      };

      for (const auto *argument : expression->arguments) {
        if (argument) { result.arguments.push_back(build_type(argument)); }
      }

      return hir_->expressions.add(std::move(result));
    }

    case ast::NodeKind::Call: {
      const auto *expression = static_cast<const ast::CallExpressionNode *>(node);

      CallExpression result{
          .info = node_info(expression),
          .callee = build_expression(expression->callee),
      };

      for (const auto *argument : expression->arguments) {
        if (argument) { result.arguments.push_back(build_expression(argument)); }
      }

      return hir_->expressions.add(std::move(result));
    }

    case ast::NodeKind::Assignment: {
      const auto *expression = static_cast<const ast::AssignmentExpressionNode *>(node);
      return hir_->expressions.add(AssignmentExpression{
          .info = node_info(expression),
          .target = build_expression(expression->target),
          .value = build_expression(expression->value),
      });
    }

    case ast::NodeKind::MemberAccess: {
      const auto *expression = static_cast<const ast::MemberAccessExpressionNode *>(node);
      return hir_->expressions.add(MemberAccessExpression{
          .info = node_info(expression),
          .base = build_expression(expression->base),
          .member = build_name(expression->member),
      });
    }

    case ast::NodeKind::IndexAccess: {
      const auto *expression = static_cast<const ast::IndexAccessExpressionNode *>(node);
      return hir_->expressions.add(IndexAccessExpression{
          .info = node_info(expression),
          .base = build_expression(expression->base),
          .index = build_expression(expression->index),
      });
    }

    case ast::NodeKind::IfExpression: {
      const auto *expression = static_cast<const ast::IfExpression *>(node);
      return hir_->expressions.add(IfExpression{
          .info = node_info(expression),
          .keyword_slice = expression->keyword_slice,
          .condition = build_expression(expression->condition),
          .then_branch = build_expression(expression->then_block),
          .else_branch = build_expression(expression->else_block),
      });
    }

    case ast::NodeKind::WhileExpression: {
      const auto *expression = static_cast<const ast::WhileExpression *>(node);
      return hir_->expressions.add(WhileExpression{
          .info = node_info(expression),
          .condition = build_expression(expression->condition),
          .body = build_expression(expression->body),
      });
    }

    case ast::NodeKind::BlockExpression: {
      const auto *block = static_cast<const ast::BlockExpression *>(node);
      BlockExpression result{
          .info = node_info(block),
          .value = build_expression(block->value),
      };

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
        case ast::NodeKind::BreakStatement:
        case ast::NodeKind::ContinueStatement:
        case ast::NodeKind::ExpressionStatement: result.items.push_back(BlockItem{build_statement(item)}); break;

        default:
          if (const auto *expression = dynamic_cast<const ast::Expression *>(item)) result.items.push_back(BlockItem{build_expression(expression)});
          break;
        }
      }

      return hir_->expressions.add(std::move(result));
    }

    case ast::NodeKind::ArrayLiteral: {
      const auto *literal = static_cast<const ast::ArrayLiteral *>(node);
      ArrayLiteral result{.info = node_info(literal)};

      for (const auto *element : literal->elements) {
        if (element) result.elements.push_back(build_expression(element));
      }

      return hir_->expressions.add(std::move(result));
    }

    case ast::NodeKind::ObjectLiteral: {
      const auto *literal = static_cast<const ast::ObjectLiteral *>(node);
      ObjectLiteral result{.info = node_info(literal)};

      for (const auto *field : literal->fields) {
        if (!field) continue;

        result.fields.push_back(ObjectLiteralField{
            .info = node_info(field),
            .key = build_expression(field->key),
            .value = build_expression(field->value),
        });
      }

      return hir_->expressions.add(std::move(result));
    }

    case ast::NodeKind::StructLiteral: {
      const auto *literal = static_cast<const ast::StructLiteral *>(node);
      StructLiteral result{
          .info = node_info(literal),
          .type_expression = build_type(literal->type),
      };

      for (const auto *field : literal->fields) {
        if (!field) continue;

        result.fields.push_back(StructLiteralField{
            .info = node_info(field),
            .name = build_name(field->name),
            .value = build_expression(field->value),
        });
      }

      return hir_->expressions.add(std::move(result));
    }

    case ast::NodeKind::MatchExpression: {
      const auto *expression = static_cast<const ast::MatchExpression *>(node);
      MatchExpression result{
          .info = node_info(expression),
          .value = build_expression(expression->value),
      };

      for (const auto *arm : expression->arms) {
        if (!arm) continue;

        result.arms.push_back(MatchArm{
            .info = node_info(arm),
            .pattern = build_pattern(arm->pattern),
            .body = build_expression(arm->body),
        });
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
      return hir_->statements.add(ExpressionStatement{
          .info = node_info(statement),
          .expression = build_expression(statement->expression),
      });
    }

    case ast::NodeKind::ReturnStatement: {
      const auto *statement = static_cast<const ast::ReturnStatement *>(node);
      return hir_->statements.add(ReturnStatement{
          .info = node_info(statement),
          .value = build_expression(statement->value),
      });
    }

    case ast::NodeKind::BreakStatement: {
      const auto *statement = static_cast<const ast::BreakStatement *>(node);
      return hir_->statements.add(BreakStatement{.info = node_info(statement)});
    }

    case ast::NodeKind::ContinueStatement: {
      const auto *statement = static_cast<const ast::ContinueStatement *>(node);
      return hir_->statements.add(ContinueStatement{.info = node_info(statement)});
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
      ModuleDeclaration result{
          .info = node_info(declaration),
          .name = build_declaration_name(declaration->name),
          .modifiers = modifiers,
      };

      for (const auto *member : declaration->declarations) {
        if (member) result.declarations.push_back(build_declaration(member));
      }

      return hir_->declarations.add(std::move(result));
    }

    case ast::NodeKind::FunctionDeclaration: {
      const auto *declaration = static_cast<const ast::FunctionDeclaration *>(node);
      FunctionDeclaration result{
          .info = node_info(declaration),
          .name = build_declaration_name(declaration->name),
          .generic_parameters = build_generic_parameters(declaration->generic_parameters),
          .return_type = build_type(declaration->return_type),
          .body = build_expression(declaration->body),
          .modifiers = modifiers,
      };

      for (const auto *parameter : declaration->parameters) {
        if (parameter) result.parameters.push_back(build_pattern(parameter));
      }

      return hir_->declarations.add(std::move(result));
    }

    case ast::NodeKind::VariableDeclaration: {
      const auto *declaration = static_cast<const ast::VariableDeclaration *>(node);
      return hir_->declarations.add(VariableDeclaration{
          .info = node_info(declaration),
          .pattern = build_pattern(declaration->pattern),
          .initializer = build_expression(declaration->initializer),
          .modifiers = modifiers,
      });
    }

    case ast::NodeKind::StructDeclaration: {
      const auto *declaration = static_cast<const ast::StructDeclaration *>(node);
      StructDeclaration result{
          .info = node_info(declaration),
          .name = build_declaration_name(declaration->name),
          .generic_parameters = build_generic_parameters(declaration->generic_parameters),
          .modifiers = modifiers,
      };

      for (const auto *composition : declaration->compositions) {
        if (composition) result.compositions.push_back(build_type(composition));
      }

      for (const auto *field : declaration->fields) {
        if (!field) continue;

        result.fields.push_back(StructField{
            .info = node_info(field),
            .name = build_name(field->name),
            .type_expression = build_type(field->type),
        });
      }

      return hir_->declarations.add(std::move(result));
    }

    case ast::NodeKind::EnumDeclaration: {
      const auto *declaration = static_cast<const ast::EnumDeclaration *>(node);
      EnumDeclaration result{
          .info = node_info(declaration),
          .name = build_declaration_name(declaration->name),
          .generic_parameters = build_generic_parameters(declaration->generic_parameters),
          .modifiers = modifiers,
      };

      for (const auto *variant : declaration->variants) {
        if (!variant) continue;

        EnumVariant item{
            .info = node_info(variant),
            .name = build_name(variant->name),
        };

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
          .info = node_info(declaration),
          .name = build_declaration_name(declaration->name),
          .generic_parameters = build_generic_parameters(declaration->generic_parameters),
          .modifiers = modifiers,
      };

      for (const auto *member : declaration->members) {
        if (member) result.members.push_back(build_declaration(member));
      }

      return hir_->declarations.add(std::move(result));
    }

    case ast::NodeKind::ImplementationDeclaration: {
      const auto *declaration = static_cast<const ast::ImplDeclaration *>(node);
      ImplementationDeclaration result{
          .info = node_info(declaration),
          .generic_parameters = build_generic_parameters(declaration->generic_parameters),
          .target = build_type(declaration->target),
          .capability = build_type(declaration->capability),
          .modifiers = modifiers,
      };

      for (const auto *member : declaration->members) {
        if (member) result.members.push_back(build_declaration(member));
      }

      return hir_->declarations.add(std::move(result));
    }

    case ast::NodeKind::ImportDeclaration: {
      const auto *declaration = static_cast<const ast::ImportDeclaration *>(node);
      ImportDeclaration result{
          .info = node_info(declaration),
          .path = build_path(declaration->name),
          .modifiers = modifiers,
      };

      if (declaration->path) {
        result.source_path = *declaration->path;
        result.has_source_path = true;
      }

      if (declaration->alias) {
        result.alias = *declaration->alias;
        result.has_alias = true;
      }

      return hir_->declarations.add(std::move(result));
    }

    case ast::NodeKind::ModuleInitDeclaration: {
      const auto *declaration = static_cast<const ast::ModuleInitDeclaration *>(node);
      return hir_->declarations.add(ModuleInitDeclaration{
          .info = node_info(declaration),
          .body = build_expression(declaration->body),
      });
    }

    case ast::NodeKind::TypeDeclaration: {
      const auto *declaration = static_cast<const ast::TypeDeclaration *>(node);
      return hir_->declarations.add(TypeDeclaration{
          .info = node_info(declaration),
          .name = build_declaration_name(declaration->name),
          .generic_parameters = build_generic_parameters(declaration->generic_parameters),
          .modifiers = modifiers,
      });
    }

    default: return DeclId::invalid();
    }
  }
};

} // namespace celestia::hir
