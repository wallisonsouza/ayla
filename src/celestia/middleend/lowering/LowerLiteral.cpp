#include "celestia/middleend/lowering/Lowering.hpp"
#include <stdexcept>

namespace celestia::lowering {

ir::ValueId Lowering::lower_number(const hir::NumberLiteral &node) {
  auto type=lower_type(node.type);
  if(!type.is_valid()) return ir::ValueId::invalid();
  const auto &semantic_type=context_.compiler.environment().types.get(node.type);
  if(semantic_type.kind==semantic::TypeKind::Primitive) {
    const auto primitive=static_cast<const semantic::PrimitiveType &>(semantic_type).primitive;
    if(primitive==semantic::PrimitiveKind::F32 || primitive==semantic::PrimitiveKind::F64) {
      auto value=context_.ir.create_value(type);
      emit(ir::InstructionKind::Constant,value,{},std::stod(node.value));
      return value;
    }
  }
  auto value=context_.ir.create_value(type);
  emit(ir::InstructionKind::Constant,value,{},static_cast<int64_t>(std::stoll(node.value,nullptr,0)));
  return value;
}

ir::ValueId Lowering::lower_string(const hir::StringLiteral &node) {
  auto type=lower_type(node.type);
  if(!type.is_valid()) return ir::ValueId::invalid();
  auto value=context_.ir.create_value(type);
  emit(ir::InstructionKind::Constant,value,{},node.value);
  return value;
}

ir::ValueId Lowering::lower_boolean(const hir::BooleanLiteral &node) {
  auto type=lower_type(node.type);
  if(!type.is_valid()) return ir::ValueId::invalid();
  auto value=context_.ir.create_value(type);
  emit(ir::InstructionKind::Constant,value,{},node.value);
  return value;
}

} // namespace celestia::lowering