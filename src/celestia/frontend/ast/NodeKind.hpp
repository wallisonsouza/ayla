#pragma once

#include <string_view>
namespace celestia::ast {

enum class NodeKind {

  Prefix,

  EnumVariantDeclaration,
  EnumVariantPattern,
  EnumVariantExpression,
  SelfPattern,
  EnumDeclaration,
  
GenericApplication,
  Unknown,
  Root,
  NumberLiteral,
  StringLiteral,
  BooleanLiteral,
  ObjectLiteral,
  StructLiteral,
  StructFieldInitializer,
  ObjectField,
  ObjectFieldList,
  CharLiteral,
  NullLiteral,
  Name,
  Interface,
  Path,
  MemberAccess,
  IndexAccess,
  IfExpression,
  WhileExpression,
  ForStatement,
  ReturnStatement,
  BreakStatement,
  ContinueStatement,
  ExpressionStatement,
  ImportDeclaration,
  StructDeclaration,
  FieldDeclaration,
  VariableDeclaration,
  FunctionDeclaration,
  OperatorDeclaration,
  ModuleDeclaration,
  ModuleInitDeclaration,
  CapabilityDeclaration,
  ImplementationDeclaration,
  Call,
  FunctionParameter,
  NativeFunctionDeclaration,
  TypeDeclaration,
  ParameterDeclaration,
  IdentifierExpression,
  Identifier,
  CallExpression,
  BinaryExpression,
  UnaryExpression,
  LiteralExpression,
  AssignmentExpression,
  BlockExpression,

  Type,
  NamedType,
  TypeReference,
  GenericType,
  GenericName,
  GenericParameter,
  FunctionType,
  ReferenceType,

  Assignment,
  MatchArm,
  MatchExpression,

  // patterns
  Pattern,
  NamedPattern,

  LiteralPattern,
  WildcardPattern,

  Error,
  ParameterList,
  ArrayLiteral
};

constexpr std::string_view node_kind_name(NodeKind kind) noexcept {

  switch (kind) {

  case NodeKind::Unknown: return "Unknown";
  case NodeKind::Root: return "Root";
  case NodeKind::NumberLiteral: return "NumberLiteral";
  case NodeKind::StringLiteral: return "StringLiteral";
  case NodeKind::BooleanLiteral: return "BooleanLiteral";
  case NodeKind::ObjectLiteral: return "ObjectLiteral";
  case NodeKind::StructLiteral: return "StructLiteral";
  case NodeKind::StructFieldInitializer: return "StructFieldInitializer";
  case NodeKind::ObjectField: return "ObjectField";
  case NodeKind::ObjectFieldList: return "ObjectFieldList";
  case NodeKind::CharLiteral: return "CharLiteral";
  case NodeKind::NullLiteral: return "NullLiteral";

  case NodeKind::Name: return "Name";
  case NodeKind::Identifier: return "Identifier";
  case NodeKind::Path: return "Path";

  case NodeKind::Interface: return "Interface";
  case NodeKind::NamedPattern: return "NamedPattern";

  case NodeKind::MemberAccess: return "MemberAccess";
  case NodeKind::IndexAccess: return "IndexAccess";
  case NodeKind::IfExpression: return "IfExpression";
  case NodeKind::WhileExpression: return "WhileExpression";
  case NodeKind::ForStatement: return "ForStatement";
  case NodeKind::ReturnStatement: return "ReturnStatement";
  case NodeKind::BreakStatement: return "BreakStatement";
  case NodeKind::ContinueStatement: return "ContinueStatement";
  case NodeKind::ExpressionStatement: return "ExpressionStatement";

  case NodeKind::ImportDeclaration: return "ImportDeclaration";
  case NodeKind::StructDeclaration: return "StructDeclaration";
  case NodeKind::FieldDeclaration: return "FieldDeclaration";

  case NodeKind::VariableDeclaration: return "VariableDeclaration";
  case NodeKind::FunctionDeclaration: return "FunctionDeclaration";
  case NodeKind::OperatorDeclaration: return "OperatorDeclaration";
  case NodeKind::ModuleDeclaration: return "ModuleDeclaration";
  case NodeKind::CapabilityDeclaration: return "CapabilityDeclaration";
  case NodeKind::ImplementationDeclaration: return "ImplementationDeclaration";

  case NodeKind::Call: return "Call";
  case NodeKind::FunctionParameter: return "FunctionParameter";
  case NodeKind::NativeFunctionDeclaration: return "NativeFunctionDeclaration";
  case NodeKind::TypeDeclaration: return "TypeDeclaration";
  case NodeKind::ParameterDeclaration: return "ParameterDeclaration";

  case NodeKind::IdentifierExpression: return "IdentifierExpression";
  case NodeKind::CallExpression: return "CallExpression";
  case NodeKind::BinaryExpression: return "BinaryExpression";
  case NodeKind::UnaryExpression: return "UnaryExpression";
  case NodeKind::LiteralExpression: return "LiteralExpression";
  case NodeKind::AssignmentExpression: return "AssignmentExpression";

  case NodeKind::Type: return "Type";
  case NodeKind::NamedType: return "NamedType";
  case NodeKind::TypeReference: return "TypeReference";
  case NodeKind::GenericType: return "GenericType";
  case NodeKind::GenericName: return "GenericName";
  case NodeKind::GenericParameter: return "GenericParameter";

  case NodeKind::Assignment: return "Assignment";
  case NodeKind::Pattern: return "Pattern";
  case NodeKind::Error: return "Error";
  case NodeKind::ParameterList: return "ParameterList";
  case NodeKind::ArrayLiteral: return "ArrayLiteral";
  case NodeKind::FunctionType: return "FunctionType";
  case NodeKind::ModuleInitDeclaration: return "ModuleInitDeclaration";
  case NodeKind::EnumVariantDeclaration: return "EnumVariant";
  case NodeKind::EnumDeclaration: return "EnumDeclaration";
  case NodeKind::BlockExpression: return "BlockExpression";
  case NodeKind::MatchArm: return "MatchArm";
  case NodeKind::MatchExpression: return "MatchExpression";
  case NodeKind::EnumVariantPattern: return "EnumVariantPattern";
  case NodeKind::LiteralPattern: return "LiteralPattern";
  case NodeKind::WildcardPattern: return "WildcardPattern";
  case NodeKind::Prefix: return "Prefix";
  case NodeKind::GenericApplication: return "GenericApplication";
  case NodeKind::EnumVariantExpression: return "EnumVariantExpression";
  case NodeKind::SelfPattern: return "SelfPattern";
  case NodeKind::ReferenceType: return "ReferenceType";
  }

  return "Unknown";
}

} // namespace celestia::ast
