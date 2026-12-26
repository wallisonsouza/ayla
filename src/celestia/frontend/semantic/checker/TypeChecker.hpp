#pragma once

#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <string>
#include <vector>

namespace celestia::semantic {

struct FlowResult { bool falls_through = true; bool returns = false; bool diverges = false; };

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

  TypeId current_function() const;
  TypeId check_declaration(hir::DeclId id);
  TypeId check_expression(hir::ExprId id, ExpectedType expected = ExpectedType::none());
  TypeId check_statement(hir::StmtId id);
  TypeId check_pattern(hir::PatternId id, ExpectedType expected);
  void bind_pattern(hir::PatternId id, TypeId type);
  TypeId resolve_type(hir::TypeExprId id);

  TypeId check_variable(hir::VariableDeclaration &node);
  TypeId check_function(hir::FunctionDeclaration &node);
  TypeId check_struct(hir::StructDeclaration &node);
  TypeId check_enum(hir::EnumDeclaration &node);
  TypeId check_module(hir::ModuleDeclaration &node);


  TypeId check_member_access(hir::MemberAccessExpression &node);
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
  FlowResult analyze_flow_expression(hir::ExprId id);
  FlowResult analyze_flow_statement(hir::StmtId id);
  FlowResult analyze_flow_block(hir::BlockExpression &node);

  void register_generic_parameters(std::vector<hir::GenericParameter> &parameters);
  TypeId make_function_type(hir::FunctionDeclaration &node);
  TypeId make_struct_type(hir::StructDeclaration &node);
  TypeId check_expected(TypeId actual, ExpectedType expected, SourceSlice actual_slice);
  TypeId binary_result_type(BinaryOperation operation, TypeId lhs, TypeId rhs) const;
  bool is_same_type(TypeId lhs, TypeId rhs) const;
  bool is_assignable(TypeId target, TypeId source) const;

  void set_type(hir::ExprId id, TypeId type);
  void set_type(hir::PatternId id, TypeId type);
  void set_type(hir::TypeExprId id, TypeId type);
  void report_type_mismatch(SourceSlice actual_slice, TypeId expected, TypeId actual, SourceSlice expected_slice = {});
  void report_invalid_type(SourceSlice slice, std::string message);
  void report_invalid_binary(SourceSlice slice, SourceSlice lhs_slice, SourceSlice rhs_slice, BinaryOperation operation, TypeId lhs, TypeId rhs);
  void report_cannot_infer(SourceSlice slice);
  void report_missing_return(SourceSlice slice, std::string name);
  void report_unreachable_code(SourceSlice slice);
  std::string describe_type(TypeId type) const;
};

} // namespace celestia::semantic
