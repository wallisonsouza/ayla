// #include "celestia/frontend/ast/expression/BoolLiteral.hpp"
// #include "celestia/frontend/ast/expression/NumberLiteral.hpp"
// #include "celestia/frontend/ast/expression/StringLiteral.hpp"

// #include "celestia/middleend/lowering/Lowering.hpp"

// #include <stdexcept>

// namespace celestia::lowering {

// ir::ValueId Lowering::lower_number_literal(const ast::NumberLiteral *node) {

//   // if (!node) throw std::logic_error("Internal Compiler Error: null NumberLiteral in lowering");

//   // auto semantic_type = context.unit.semantic.type(node);

//   // if (!semantic_type.is_valid()) throw std::logic_error("Internal Compiler Error: NumberLiteral has no semantic type");

//   // ir::TypeId type = lower_type(semantic_type);

//   // if (!type.is_valid()) throw std::logic_error("Internal Compiler Error: failed to lower NumberLiteral type");

//   // auto value = context.ir.create_constant(type, node->value);

//   // if (!value.is_valid()) throw std::logic_error("Internal Compiler Error: failed to create numeric constant");

//   // return value;
// }

// ir::ValueId Lowering::lower_string_literal(const ast::StringLiteral *node) {

//   // if (!node) throw std::logic_error("Internal Compiler Error: null StringLiteral in lowering");

//   // auto semantic_type = context.unit.semantic.type(node);

//   // if (!semantic_type.is_valid()) throw std::logic_error("Internal Compiler Error: StringLiteral has no semantic type");

//   // ir::TypeId type = lower_type(semantic_type);

//   // if (!type.is_valid()) throw std::logic_error("Internal Compiler Error: failed to lower StringLiteral type");

//   // auto value = context.ir.create_constant(type, node->value);

//   // if (!value.is_valid()) throw std::logic_error("Internal Compiler Error: failed to create string constant");

//   // return value;
// }

// ir::ValueId Lowering::lower_bool_literal(const ast::BoolLiteral *node) {

//   // if (!node) throw std::logic_error("Internal Compiler Error: null BoolLiteral in lowering");

//   // auto semantic_type = context.unit.semantic.type(node);

//   // if (!semantic_type.is_valid()) throw std::logic_error("Internal Compiler Error: BoolLiteral has no semantic type");

//   // ir::TypeId type = lower_type(semantic_type);

//   // if (!type.is_valid()) throw std::logic_error("Internal Compiler Error: failed to lower BoolLiteral type");

//   // auto value = context.ir.create_constant(type, node->value);

//   // if (!value.is_valid()) throw std::logic_error("Internal Compiler Error: failed to create boolean constant");

//   // return value;
// }

// } // namespace celestia::lowering