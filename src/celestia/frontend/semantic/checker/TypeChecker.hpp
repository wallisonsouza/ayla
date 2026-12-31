#pragma once

#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/flow/FlowAnalyzer.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <string_view>
#include <vector>

namespace celestia::semantic {

struct ExpectedType {
  TypeId type = TypeId::invalid();
  SourceSlice slice{};

  [[nodiscard]] bool is_valid() const { return type.is_valid(); }
  static ExpectedType none() { return {}; }
};

class TypeChecker {
public:
  explicit TypeChecker(SemanticContext &context);
  void check_root();

private:
  SemanticContext &context;
  hir::HIR &hir_;
  std::vector<TypeId> function_stack;
  std::vector<TypeId> self_type_stack;
  std::size_t loop_depth = 0;
  FlowAnalyzer flow_analyzer;

  bool register_generic_parameters(std::vector<hir::GenericParameter> &parameters, SourceSlice slice);
  TypeId declare_generic_type(SymbolId symbol, TypeId definition, std::vector<hir::GenericParameter> &parameters, SourceSlice slice);
  TypeId current_function() const;
  TypeId check_declaration(hir::DeclId id);
  void declare_types(const std::vector<hir::DeclId> &declarations);
  void check_types(const std::vector<hir::DeclId> &declarations);
  void check_declarations(const std::vector<hir::DeclId> &declarations);
  TypeId check_expression(hir::ExprId id, ExpectedType expected = ExpectedType::none());
  TypeId check_statement(hir::StmtId id);
  TypeId check_pattern(hir::PatternId id, ExpectedType expected);
  TypeId check_named_pattern(hir::NamedPattern &node, ExpectedType expected);
  TypeId check_self_pattern(hir::SelfPattern &node, ExpectedType expected);
  TypeId check_enum_variant_pattern(hir::EnumVariantPattern &node, ExpectedType expected);
  TypeId check_wildcard_pattern(hir::WildcardPattern &node, ExpectedType expected);
  void bind_pattern(hir::PatternId id, TypeId type);
  TypeId resolve_type(hir::TypeExprId id);

  TypeId check_variable(hir::VariableDeclaration &node);
  TypeId check_function(hir::FunctionDeclaration &node);
  TypeId check_struct_type(hir::StructDeclaration &node);
  TypeId check_enum_type(hir::EnumDeclaration &node);
  TypeId check_module(hir::ModuleDeclaration &node);
  TypeId check_capability(hir::CapabilityDeclaration &node);
  TypeId check_implementation(hir::ImplementationDeclaration &node);
  void check_capability_types(hir::CapabilityDeclaration &node);
  void check_implementation_types(hir::ImplementationDeclaration &node);
  void check_implementation_conformance(hir::ImplementationDeclaration &node);

  TypeId check_member_access(hir::MemberAccessExpression &node);
  TypeId get_member_type(TypeId type, std::string_view name);
  const EnumVariant *resolve_enum_variant(TypeId type, std::string_view name, SourceSlice slice, SymbolId &symbol);
  TypeId get_array_element_type(TypeId type) const;
  TypeId check_return(hir::ReturnStatement &node);
  TypeId check_binary(hir::BinaryExpression &node);
  TypeId check_call(hir::CallExpression &node);
  TypeId check_generic_application(hir::GenericApplicationExpression &node);
  TypeId substitute_generic_type(TypeId type, const std::vector<TypeId> &parameters, const std::vector<TypeId> &arguments);
  TypeId check_enum_constructor(hir::CallExpression &node, hir::MemberAccessExpression &member, TypeId enum_id);
  TypeId check_block(hir::BlockExpression &node, ExpectedType expected);
  TypeId check_array(hir::ArrayLiteral &node, ExpectedType expected);
  TypeId check_struct_literal(hir::StructLiteral &node, ExpectedType expected);
  TypeId check_if(hir::IfExpression &node, ExpectedType expected);

  // void register_generic_parameters(std::vector<hir::GenericParameter> &parameters);
  void declare_function_type(hir::FunctionDeclaration &node);
  TypeId check_function_type(hir::FunctionDeclaration &node);
  void declare_struct_type(hir::StructDeclaration &node);
  void declare_enum_type(hir::EnumDeclaration &node);
  void declare_capability_type(hir::CapabilityDeclaration &node);
  bool is_capability_type(TypeId type) const;
  // void declare_generic_type(hir::TypeDeclaration &node);
  TypeId check_expected(TypeId actual, ExpectedType expected, SourceSlice actual_slice);
  TypeId binary_result_type(BinaryOperation operation, TypeId lhs, TypeId rhs) const;
  bool is_same_type(TypeId lhs, TypeId rhs) const;
  bool is_assignable(TypeId target, TypeId source) const;

  void set_type(hir::ExprId id, TypeId type);
  void set_type(hir::PatternId id, TypeId type);
  void set_type(hir::TypeExprId id, TypeId type);
};

} // namespace celestia::semantic
