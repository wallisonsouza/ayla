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
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();
  semantic::ModuleId module = semantic::ModuleId::invalid();
};

struct Name {
  NodeInfo info;
  std::string text;
};
struct GenericParameter {
  NodeInfo info;
  Name name;
  std::vector<TypeExprId> constraints;
};

enum class Modifier : uint8_t { Mutable, Static, Extern, Export };

struct NamedPattern {
  NodeInfo info;
  Name name;
  TypeExprId annotation;
};
struct EnumVariantPattern {
  NodeInfo info;
  Name name;
  std::vector<PatternId> arguments;
};
struct WildcardPattern {
  NodeInfo info;
};
using Pattern = std::variant<NamedPattern, EnumVariantPattern, WildcardPattern>;

struct NamedType {
  NodeInfo info;
  Name name;
};
struct GenericType {
  NodeInfo info;
  Name name;
  std::vector<TypeExprId> arguments;
};
struct FunctionType {
  NodeInfo info;
  std::vector<TypeExprId> parameters;
  TypeExprId return_type;
};
using TypeExpression = std::variant<NamedType, GenericType, FunctionType>;

struct NumberLiteral {
  NodeInfo info;
  std::string value;
};
struct StringLiteral {
  NodeInfo info;
  std::string value;
};
struct BooleanLiteral {
  NodeInfo info;
  bool value = false;
};
struct NullLiteral {
  NodeInfo info;
};
struct IdentifierExpression {
  NodeInfo info;
  Name name;
};
struct BinaryExpression {
  NodeInfo info;
  BinaryOperation operation{};
  ExprId lhs;
  ExprId rhs;
};
struct UnaryExpression {
  NodeInfo info;
  UnaryOperation operation{};
  ExprId operand;
};
struct CallExpression {
  NodeInfo info;
  ExprId callee;
  std::vector<TypeExprId> generic_arguments;
  std::vector<ExprId> arguments;
};
struct AssignmentExpression {
  NodeInfo info;
  ExprId target;
  ExprId value;
};
struct MemberAccessExpression {
  NodeInfo info;
  ExprId base;
  Name member;
};
struct IndexAccessExpression {
  NodeInfo info;
  ExprId base;
  ExprId index;
};
struct IfExpression {
  NodeInfo info;
  ExprId condition;
  ExprId then_branch;
  ExprId else_branch;
};
struct WhileExpression {
  NodeInfo info;
  ExprId condition;
  ExprId body;
};
struct ArrayLiteral {
  NodeInfo info;
  std::vector<ExprId> elements;
};
struct ObjectLiteralField {
  NodeInfo info;
  ExprId key;
  ExprId value;
};
struct ObjectLiteral {
  NodeInfo info;
  std::vector<ObjectLiteralField> fields;
};
struct StructLiteralField {
  NodeInfo info;
  Name name;
  ExprId value;
};
struct StructLiteral {
  NodeInfo info;
  TypeExprId type;
  std::vector<StructLiteralField> fields;
};
struct MatchArm {
  NodeInfo info;
  PatternId pattern;
  ExprId body;
};
struct MatchExpression {
  NodeInfo info;
  ExprId value;
  std::vector<MatchArm> arms;
};

struct BlockItem {
  std::variant<DeclId, StmtId, ExprId> value;
};
struct BlockExpression {
  NodeInfo info;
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
  PatternId pattern;
  ExprId initializer;
  std::vector<Modifier> modifiers;
};
struct FunctionDeclaration {
  NodeInfo info;
  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<PatternId> parameters;
  TypeExprId return_type;
  ExprId body;
  std::vector<Modifier> modifiers;
};
struct StructField {
  NodeInfo info;
  Name name;
  TypeExprId type;
};
struct StructDeclaration {
  NodeInfo info;
  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<TypeExprId> compositions;
  std::vector<StructField> fields;
  std::vector<Modifier> modifiers;
};
struct EnumVariant {
  NodeInfo info;
  Name name;
  std::vector<TypeExprId> payload;
};
struct EnumDeclaration {
  NodeInfo info;
  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<EnumVariant> variants;
  std::vector<Modifier> modifiers;
};
struct CapabilityDeclaration {
  NodeInfo info;
  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<DeclId> members;
  std::vector<Modifier> modifiers;
};
struct ImplementationDeclaration {
  NodeInfo info;
  std::vector<GenericParameter> generic_parameters;
  TypeExprId target;
  TypeExprId capability;
  std::vector<DeclId> members;
  std::vector<Modifier> modifiers;
};
struct ImportDeclaration {
  NodeInfo info;
  Name name;
  std::string path;
  std::string alias;
  bool has_path = false;
  bool has_alias = false;
  std::vector<Modifier> modifiers;
};
struct ModuleInitDeclaration {
  NodeInfo info;
  ExprId body;
};
struct ModuleDeclaration {
  NodeInfo info;
  Name name;
  std::vector<DeclId> declarations;
  std::vector<Modifier> modifiers;
};
struct TypeDeclaration {
  NodeInfo info;
  Name name;
  std::vector<GenericParameter> generic_parameters;
  std::vector<Modifier> modifiers;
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
