
#pragma once

#include "celestia/core/operators/BinaryOperation.hpp"
#include "celestia/core/operators/UnaryOperation.hpp"
#include "celestia/core/token/Location.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/middleend/hir/HIRIds.hpp"
#include "celestia/middleend/hir/Modifiers.hpp"
#include "celestia/module/ModuleId.hpp"

#include <string>
#include <variant>
#include <vector>

namespace celestia::hir {

struct GenericInstantiation {
  semantic::SymbolId function = semantic::SymbolId::invalid();
  std::vector<semantic::TypeId> arguments;
  semantic::SymbolId specialized_symbol = semantic::SymbolId::invalid();
  DeclId specialized_declaration{};
};

struct NodeInfo {
  SourceSlice slice{};
};

// ============================================================
// Names and paths
// ============================================================

struct Name {
  NodeInfo info{};
  std::string text{};
};

struct Path {
  NodeInfo info{};
  std::vector<Name> segments{};

  bool empty() const { return segments.empty(); }

  std::size_t size() const { return segments.size(); }

  const Name &last() const { return segments.back(); }

  std::string get_str() const {
    std::string result;

    for (std::size_t i = 0; i < segments.size(); ++i) {
      if (i > 0) result += "::";
      result += segments[i].text;
    }

    return result;
  }
};

// ============================================================
// Patterns
// ============================================================

struct GenericParameter {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name{};
  std::vector<TypeExprId> constraints{};
};

struct NamedPattern {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name{};
  TypeExprId annotation{};
};

struct EnumVariantPattern {
  NodeInfo info{};
  semantic::SymbolId parent = semantic::SymbolId::invalid();
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Path path{};
  std::vector<PatternId> arguments{};
};

struct WildcardPattern {
  NodeInfo info{};
};

struct SelfPattern {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  bool by_reference = false;
  bool mutable_receiver = false;
};

using Pattern = std::variant<NamedPattern, EnumVariantPattern, WildcardPattern, SelfPattern>;

// ============================================================
// Types
// ============================================================

struct NamedType {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Path path{};
};

struct GenericType {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Path path{};
  std::vector<TypeExprId> arguments{};
};

struct FunctionType {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<TypeExprId> parameters{};
  TypeExprId return_type{};
};

using TypeExpression = std::variant<NamedType, GenericType, FunctionType>;

// ============================================================
// Expressions
// ============================================================

struct NumberLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  std::string value{};
};

struct StringLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  std::string value{};
};

struct BooleanLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  bool value = false;
};

struct NullLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();
};

struct IdentifierExpression {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Path path{};
};

struct BinaryExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  BinaryOperation operation{};
  ExprId lhs{};
  ExprId rhs{};
};

struct UnaryExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  UnaryOperation operation{};
  ExprId operand{};
};

// Applies generic type arguments to an expression.
// Example: identity<Int>, math::identity<Int>
struct GenericApplicationExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId expression{};
  std::vector<TypeExprId> arguments{};
};

struct CallExpression {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId callee{};
  std::vector<ExprId> arguments{};
  // Concrete generic arguments inferred by the TypeChecker for this call.
  std::vector<semantic::TypeId> inferred_generic_arguments{};
};

struct AssignmentExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId target{};
  ExprId value{};
};

// Member access uses '.', not '::'.
// Example: player.position.x
struct MemberAccessExpression {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId base{};
  Name member{};
  // Generic arguments inferred from the matching generic implementation.
  std::vector<semantic::TypeId> inferred_generic_arguments{};
};

struct IndexAccessExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId base{};
  ExprId index{};
};

struct IfExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();
  SourceSlice keyword_slice{};

  ExprId condition{};
  ExprId then_branch{};
  ExprId else_branch{};
};

struct WhileExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId condition{};
  ExprId body{};
};

struct ArrayLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<ExprId> elements{};
};

struct ObjectLiteralField {
  NodeInfo info{};

  ExprId key{};
  ExprId value{};
};

struct ObjectLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<ObjectLiteralField> fields{};
};

struct StructLiteralField {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();

  Name name{};
  ExprId value{};
};

struct StructLiteral {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  TypeExprId type_expression{};
  std::vector<StructLiteralField> fields{};
};

struct EnumVariantExpression {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name{};
  std::vector<ExprId> arguments{};
};

struct MatchArm {
  NodeInfo info{};
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  PatternId pattern{};
  ExprId body{};
};

struct MatchExpression {
  NodeInfo info{};
  semantic::TypeId type = semantic::TypeId::invalid();

  ExprId value{};
  std::vector<MatchArm> arms{};
};

struct BlockItem {
  std::variant<DeclId, StmtId, ExprId> value{};
};

struct BlockExpression {
  NodeInfo info{};
  semantic::ScopeId scope = semantic::ScopeId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  std::vector<BlockItem> items{};
  ExprId value{};
};

using Expression = std::variant<NumberLiteral,
                                EnumVariantExpression,
                                StringLiteral,
                                BooleanLiteral,
                                NullLiteral,
                                IdentifierExpression,
                                BinaryExpression,
                                UnaryExpression,
                                GenericApplicationExpression,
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

// ============================================================
// Statements
// ============================================================

struct ExpressionStatement {
  NodeInfo info{};
  ExprId expression{};
};

struct ReturnStatement {
  NodeInfo info{};
  ExprId value{};
};

struct BreakStatement {
  NodeInfo info{};
};

struct ContinueStatement {
  NodeInfo info{};
};

using Statement = std::variant<ExpressionStatement, ReturnStatement, BreakStatement, ContinueStatement>;

// ============================================================
// Declarations
// ============================================================

struct VariableDeclaration {
  NodeInfo info{};
  PatternId pattern{};
  ExprId initializer{};
  Modifiers modifiers{};
};

struct FunctionDeclaration {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name{};
  std::vector<GenericParameter> generic_parameters{};
  std::vector<PatternId> parameters{};
  TypeExprId return_type{};
  ExprId body{};
  Modifiers modifiers{};
};

struct StructField {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name{};
  TypeExprId type_expression{};
};

struct StructDeclaration {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name{};
  std::vector<GenericParameter> generic_parameters{};
  std::vector<TypeExprId> compositions{};
  std::vector<StructField> fields{};
  Modifiers modifiers{};
};

struct EnumVariant {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();

  Name name{};
  std::vector<TypeExprId> payload{};
};

struct EnumDeclaration {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name{};
  std::vector<GenericParameter> generic_parameters{};
  std::vector<EnumVariant> variants{};
  Modifiers modifiers{};
};

struct CapabilityDeclaration {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name{};
  std::vector<GenericParameter> generic_parameters{};
  std::vector<DeclId> members{};
  Modifiers modifiers{};
};

struct ImplementationDeclaration {
  NodeInfo info{};
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  std::vector<GenericParameter> generic_parameters{};
  TypeExprId target{};
  TypeExprId capability{};
  std::vector<DeclId> members{};
  Modifiers modifiers{};
};

struct ImportDeclaration {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();

  Path path{};
  std::string source_path{};
  bool has_source_path = false;
  std::string alias{};
  bool has_alias = false;
  Modifiers modifiers{};
};

struct ModuleInitDeclaration {
  NodeInfo info{};
  ExprId body{};
};

struct ModuleDeclaration {
  NodeInfo info{};
  module::ModuleId module = module::ModuleId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name{};
  std::vector<DeclId> declarations{};
  Modifiers modifiers{};
};

struct TypeDeclaration {
  NodeInfo info{};
  semantic::SymbolId symbol = semantic::SymbolId::invalid();
  semantic::TypeId type = semantic::TypeId::invalid();
  semantic::ScopeId scope = semantic::ScopeId::invalid();

  Name name{};
  std::vector<GenericParameter> generic_parameters{};
  Modifiers modifiers{};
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
