#pragma once

#include "celestia/middleend/lowering/LoweringContext.hpp"
#include "celestia/middleend/ir/InstructionKind.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include <string_view>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace celestia::lowering {
class Lowering {
public:
  explicit Lowering(LoweringContext &context) : context_(context) {}
  void declare_module_functions(hir::DeclId module_id);
  void lower_module(hir::DeclId module_id);

private:
  LoweringContext &context_;

  void lower_declaration(hir::DeclId id);
  void declare_function(const hir::FunctionDeclaration &node);
  void lower_function_body(const hir::FunctionDeclaration &node);
  void lower_variable(const hir::VariableDeclaration &node);
  void bind_pattern(hir::PatternId id, ir::ValueId value);
  bool lower_pattern_test(hir::PatternId id, ir::ValueId value,
                          ir::BlockId success, ir::BlockId failure);
  bool lower_pattern_bind(hir::PatternId id, ir::ValueId value,
                          ir::BlockId success);
  bool lower_named_pattern(const hir::NamedPattern &pattern,
                           ir::ValueId value, ir::BlockId success);
  bool lower_wildcard_pattern(ir::BlockId success);
  bool lower_enum_pattern_test(const hir::EnumVariantPattern &pattern,
                               ir::ValueId value, ir::BlockId success,
                               ir::BlockId failure);
  bool lower_enum_pattern_bind(const hir::EnumVariantPattern &pattern,
                               ir::ValueId value, ir::BlockId success);
  ir::ValueId lower_block(const hir::BlockExpression &node);
  void lower_statement(hir::StmtId id);
  bool block_terminated(ir::BlockId block) const;
  ir::ValueId lower_expression(hir::ExprId id);
  ir::ValueId lower_number(const hir::NumberLiteral &node);
  ir::ValueId lower_string(const hir::StringLiteral &node);
  ir::ValueId lower_boolean(const hir::BooleanLiteral &node);
  ir::ValueId lower_identifier(const hir::IdentifierExpression &node);
  ir::ValueId lower_binary(const hir::BinaryExpression &node);
  ir::ValueId lower_if(const hir::IfExpression &node);
  ir::ValueId lower_match(const hir::MatchExpression &node);
  ir::ValueId lower_call(const hir::CallExpression &node);
  ir::ValueId lower_struct_literal(const hir::StructLiteral &node);
  ir::ValueId lower_member_access(const hir::MemberAccessExpression &node);
  ir::ValueId lower_enum_variant_access(const hir::MemberAccessExpression &node, ir::TypeId lowered_type);
  ir::ValueId lower_struct_field_access(const hir::MemberAccessExpression &node, ir::TypeId lowered_type);
  ir::ValueId lower_enum_tag(ir::ValueId value);
  ir::ValueId lower_enum_payload(ir::ValueId value, ir::ValueId tag,
                                 int64_t payload_index, semantic::TypeId payload_type);
  ir::TypeId lower_type(semantic::TypeId id);
  bool has_unresolved_generic(semantic::TypeId id) const;
  ir::TypeId lower_primitive_type(semantic::TypeId id, const semantic::PrimitiveType &type);
  ir::TypeId lower_function_type(semantic::TypeId id, const semantic::FunctionType &type);
  ir::TypeId lower_enum_type(semantic::TypeId id, const semantic::EnumType &type);
  ir::TypeId lower_struct_type(semantic::TypeId id, const semantic::StructType &type);
  ir::TypeId lower_generic_instance_type(semantic::TypeId id, const semantic::GenericInstanceType &type);
  ir::InstructionId emit(ir::InstructionKind kind, ir::ValueId result,
                         std::vector<ir::ValueId> operands = {},
                         std::variant<std::monostate,bool,char,int64_t,uint64_t,float,double,std::string> data = {},
                         ir::FunctionId callee = ir::FunctionId::invalid(),
                         ir::ModuleId callee_module = ir::ModuleId::invalid());
};
} // namespace celestia::lowering
