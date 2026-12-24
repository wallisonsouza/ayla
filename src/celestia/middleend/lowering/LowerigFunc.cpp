// #include "celestia/frontend/ast/NodeCast.hpp"
// #include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
// #include "celestia/middleend/lowering/Lowering.hpp"

// #include <stdexcept>

// namespace celestia::lowering {

// const semantic::FunctionType &Lowering::get_function_type(const ast::FunctionDeclaration *node) const {

//   if (!node) throw std::runtime_error("null FunctionDeclaration");

//   const auto symbol_id = context.unit.semantic.symbol(node);

//   if (!symbol_id.is_valid()) throw std::runtime_error("FunctionDeclaration has no SymbolId");

//   const auto &env = context.compiler.environment();
//   const auto &symbol = env.symbols.get(symbol_id);

//   if (!symbol.type.is_valid()) throw std::runtime_error("function symbol has no TypeId");

//   const auto &type = env.types.get(symbol.type);

//   if (type.kind != semantic::TypeKind::Function) throw std::runtime_error("function symbol does not reference a FunctionType");

//   const auto &function_type = static_cast<const semantic::FunctionType &>(type);

//   if (!function_type.return_type.is_valid()) throw std::runtime_error("function has invalid return type");

//   return function_type;
// }

// void Lowering::lower_function_parameters(const ast::FunctionDeclaration *node, ir::FunctionId function_id) {

//   for (const auto *parameter : node->parameters) {

//     if (!parameter) throw std::runtime_error("null function parameter");

//     if (parameter->kind != ast::NodeKind::NamedPattern) throw std::runtime_error("unsupported function parameter pattern");

//     const auto *named = static_cast<const ast::NamedPattern *>(parameter);

//     if (!named->name) throw std::runtime_error("NamedPattern has no name");

//     const auto symbol_id = context.unit.semantic.symbol(parameter);

//     if (!symbol_id.is_valid()) throw std::runtime_error("function parameter has no SymbolId");

//     const auto semantic_type = context.unit.semantic.type(parameter);

//     if (!semantic_type.is_valid()) throw std::runtime_error("function parameter has no semantic type");

//     const auto parameter_type = lower_type(semantic_type);

//     if (!parameter_type.is_valid()) throw std::runtime_error("failed to lower function parameter type");

//     const auto parameter_name = context.global().intern_string(named->name->str);

//     if (!parameter_name.is_valid()) throw std::runtime_error("failed to intern parameter name");

//     const auto value = context.ir.create_value(parameter_type);

//     if (!value.is_valid()) throw std::runtime_error("failed to create parameter IR value");

//     context.ir.add_function_parameter(function_id, parameter_name, value);

//     const auto [it, inserted] = context.value_map.emplace(symbol_id, value);

//     if (!inserted) throw std::runtime_error("duplicate parameter SymbolId in lowering");
//   }
// }

// void Lowering::lower_function_declaration(const ast::FunctionDeclaration *node) {

//   // if (!node) throw std::runtime_error("null FunctionDeclaration");

//   // if (!node->name) throw std::runtime_error("FunctionDeclaration has no name");

//   // const auto symbol_id = context.unit.semantic.symbol(node);

//   // if (!symbol_id.is_valid()) throw std::runtime_error("FunctionDeclaration has no SymbolId");

//   // const auto &function_type = get_function_type(node);

//   // const auto name = context.global().intern_string(node->name->get_str());

//   // if (!name.is_valid()) throw std::runtime_error("failed to intern function name");

//   // const auto return_type = lower_type(function_type.return_type);

//   // if (!return_type.is_valid()) throw std::runtime_error("failed to lower function return type");

//   // const auto function_id = context.ir.create_function(name, return_type);

//   // if (!function_id.is_valid()) throw std::runtime_error("failed to create IR function");

//   // const auto [it, inserted] = context.function_map.emplace(symbol_id, function_id);

//   // if (!inserted) throw std::runtime_error("function already has an IR declaration");

//   // lower_function_parameters(node, function_id);
// }

// // void Lowering::lower_function_body(const ast::FunctionDeclaration *node) {

// //   if (!node) throw std::runtime_error("null FunctionDeclaration");

// //   if (!node->body) throw std::runtime_error("function has no body");

// //   const auto symbol_id = context.unit.semantic.symbol(node);

// //   if (!symbol_id.is_valid()) throw std::runtime_error("FunctionDeclaration has no SymbolId");

// //   const auto it = context.function_map.find(symbol_id);

// //   if (it == context.function_map.end()) throw std::runtime_error("function has no IR declaration");

// //   context.ir.set_current_function(it->second);

// //   lower_block_expression(node->body);

// //   context.ir.set_current_function(ir::FunctionId::invalid());
// // }

// } // namespace celestia::lowering