
#pragma once

#include "celestia/core/operators/BinaryOperation.hpp"
#include "celestia/core/operators/UnaryOperation.hpp"
#include "celestia/core/token/Location.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/middleend/hir/HIRIds.hpp"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace celestia::hir {

struct NodeInfo {
  SourceSlice slice{};
};

struct Name {
  NodeInfo info;
  std::string text;
};

struct GenericParameter {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
  std::vector<TypeExprId> constraints;
};

enum class Modifier : uint8_t {
  None    = 0,
  Mutable = 1u << 0,
  Static  = 1u << 1,
  Extern  = 1u << 2,
  Export  = 1u << 3
};

constexpr Modifier operator|(Modifier lhs, Modifier rhs) {
  return static_cast<Modifier>(
      static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
}

constexpr Modifier operator&(Modifier lhs, Modifier rhs) {
  return static_cast<Modifier>(
      static_cast<uint8_t>(lhs) & static_cast<uint8_t>(rhs));
}

struct ModifierInfo {
  Modifier modifier = Modifier::None;
  SourceSlice slice{};
};

struct Modifiers {
  Modifier flags = Modifier::None;
  std::vector<ModifierInfo> locations;

  constexpr bool has(Modifier modifier) const {
    return (flags & modifier) != Modifier::None;
  }

  void add(Modifier modifier, SourceSlice slice) {
    flags = flags | modifier;
    locations.push_back(ModifierInfo{modifier, slice});
  }

  const SourceSlice* find(Modifier modifier) const {
    for (const auto& location : locations) {
      if (location.modifier == modifier)
        return &location.slice;
    }
    return nullptr;
  }
};

struct NamedPattern {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
  TypeExprId annotation;
};

struct EnumVariantPattern {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
  std::vector<PatternId> arguments;
};

struct WildcardPattern {
  NodeInfo info;
};

using Pattern = std::variant<NamedPattern, EnumVariantPattern, WildcardPattern>;

// ============================================================
// Types
// ============================================================

struct NamedType {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
};

struct GenericType {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
  std::vector<TypeExprId> arguments;
};

struct FunctionType {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<TypeExprId> parameters;
  TypeExprId return_type;
};

using TypeExpression = std::variant<NamedType, GenericType, FunctionType>;

struct NumberLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  std::string value;
};

struct StringLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  std::string value;
};

struct BooleanLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  bool value = false;
};

struct NullLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();
};

struct IdentifierExpression {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
};

struct BinaryExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  BinaryOperation operation{};
  ExprId lhs;
  ExprId rhs;
};

struct UnaryExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  UnaryOperation operation{};
  ExprId operand;
};

struct CallExpression {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId callee;
  std::vector<TypeExprId> generic_arguments;
  std::vector<ExprId> arguments;
};

struct AssignmentExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId target;
  ExprId value;
};

struct MemberAccessExpression {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId base;
  Name member;
};

struct IndexAccessExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId base;
  ExprId index;
};

struct IfExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId condition;
  ExprId then_branch;
  ExprId else_branch;
};

struct WhileExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId condition;
  ExprId body;
};

struct ArrayLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<ExprId> elements;
};

struct ObjectLiteralField {
  NodeInfo info;

  ExprId key;
  ExprId value;
};

struct ObjectLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<ObjectLiteralField> fields;
};

struct StructLiteralField {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();

  Name name;
  ExprId value;
};

struct StructLiteral {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  TypeExprId type_expression;
  std::vector<StructLiteralField> fields;
};

struct MatchArm {
  NodeInfo info;
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  PatternId pattern;
  ExprId body;
};

struct MatchExpression {
  NodeInfo info;
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId value;
  std::vector<MatchArm> arms;
};

struct BlockItem {
  std::variant<DeclId, StmtId, ExprId> value;
};

struct BlockExpression {
  NodeInfo info;
  semantic::ScopeId scope = semantic::ScopeId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<BlockItem> items;
  ExprId value;
};

using Expression = std::variant<NumberLiteral,
                                StringLiteral,
                                BooleanLiteral,
                                NullLiteral,
                                IdentifierExpression,
                                BinaryExpression,
                                UnaryExpression,
                                CallExpression,
                                AssignmentExpression,
                                MemberAccessExpression,
                                IndexAccessExpression,
                                IfExpression,
                                WhileExpression,
                                BlockExpression,
                                ArrayLiteral,
                                ObjectLiteral,
                                StructLiteral,
                                MatchExpression>;

struct ExpressionStatement {
  NodeInfo info;
  ExprId expression;
};

struct ReturnStatement {
  NodeInfo info;
  ExprId value;
};

using Statement = std::variant<ExpressionStatement, ReturnStatement>;

struct VariableDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  PatternId pattern;
  ExprId initializer;
  Modifiers modifiers;
};

struct FunctionDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<PatternId> parameters;
  TypeExprId return_type;
  ExprId body;
  Modifiers modifiers;
};

struct StructField {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
  TypeExprId type_expression;
};

struct StructDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<TypeExprId> compositions;
  std::vector<StructField> fields;
  Modifiers modifiers;
};

struct EnumVariant {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name;
  std::vector<TypeExprId> payload;
};

struct EnumDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<EnumVariant> variants;
  Modifiers modifiers;
};

struct CapabilityDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<DeclId> members;
  Modifiers modifiers;
};

struct ImplementationDeclaration {
  NodeInfo info;
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  std::vector<GenericParameter> generic_parameters;
  TypeExprId target;
  TypeExprId capability;
  std::vector<DeclId> members;
  Modifiers modifiers;
};

struct ImportDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();

  Name name;
  std::string path;
  std::string alias;
  bool has_path = false;
  bool has_alias = false;
  Modifiers modifiers;
};

struct ModuleInitDeclaration {
  NodeInfo info;
  ExprId body;
};

struct ModuleDeclaration {
  NodeInfo info;
  semantic::ModuleId module = semantic::ModuleId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name;
  std::vector<DeclId> declarations;
  Modifiers modifiers;
};

struct TypeDeclaration {
  NodeInfo info;
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name;
  std::vector<GenericParameter> generic_parameters;
  Modifiers modifiers;
};

using Declaration = std::variant<VariableDeclaration,
                                 FunctionDeclaration,
                                 StructDeclaration,
                                 EnumDeclaration,
                                 CapabilityDeclaration,
                                 ImplementationDeclaration,
                                 ImportDeclaration,
                                 ModuleInitDeclaration,
                                 ModuleDeclaration,
                                 TypeDeclaration>;

} // namespace celestia::hir
