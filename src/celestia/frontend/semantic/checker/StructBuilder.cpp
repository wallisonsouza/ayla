// #include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "debug/Trace.hpp"

// namespace celestia::semantic {

// TypeId TypeChecker::build_struct_type(ast::StructDeclaration *node) {
//   assert(node);

//   debug::Trace::header(debug::Category::TypeChecker, "Building struct type");
//   debug::Trace::log(debug::Category::TypeChecker, "Field count: {}, composition count: {}", node->fields.size(), node->compositions.size());

//   auto &semantic = context.unit.semantic;

//   SymbolId symbol_id = semantic.symbol(node);

//   if (!symbol_id.is_valid()) {
//     internal_error("struct declaration has no associated symbol");
//   }

//   TypeId type_id = context.get_env().types.get_or_create(symbol_id, TypeKind::Struct);

//   if (!type_id.is_valid()) {
//     internal_error("failed to create struct type");
//   }

//   auto &symbol = context.get_env().symbols.get(symbol_id);
//   symbol.type = type_id;

//   auto &type = context.get_env().types.get(type_id);
//   if (type.kind != TypeKind::Struct) internal_error("struct symbol is associated with a non-struct type");
//   auto &struct_type = static_cast<StructType &>(type);

//   struct_type.members.clear();

//   if (!build_struct_compositions(node, struct_type)) return TypeId::invalid();

//   if (!build_struct_fields(node, struct_type)) return TypeId::invalid();

//   debug::Trace::log(debug::Category::TypeChecker, "Struct type built: TypeId={}, member count={}", type_id.index(), struct_type.members.size());
//   return type_id;
// }

// bool TypeChecker::build_struct_compositions(ast::StructDeclaration *node, StructType &struct_type) {
//   assert(node);

//   auto &semantic = context.unit.semantic;

//   for (auto *composition : node->compositions) {
//     if (!composition) internal_error("null struct composition in AST");

//     TypeId composed_type = infer(composition);

//     if (!composed_type.is_valid()) {
//       return false;
//     }

//     semantic.set_type(composition, composed_type);

//     const auto &composed = context.get_env().types.get(composed_type);

//     if (composed.kind != TypeKind::Struct) {
//       report_error(composition, "struct composition must refer to a struct type");
//       return false;
//     }

//     const auto &composed_struct = static_cast<const StructType &>(composed);

//     for (const auto &[name, member_type] : composed_struct.members) {
//       if (struct_type.has_member(name)) {
//         report_error(composition, "duplicate field '" + name + "'");
//         return false;
//       }

//       struct_type.add_member(name, member_type);
//     }
//   }

//   return true;
// }

// bool TypeChecker::build_struct_fields(ast::StructDeclaration *node, StructType &struct_type) {
//   assert(node);

//   auto &semantic = context.unit.semantic;

//   for (auto *field : node->fields) {
//     if (!field) internal_error("null field in struct declaration AST");

//     if (!field->name) {
//       report_error(field, "struct field has no name");
//       return false;
//     }

//     const auto &name = field->name->str;

//     if (struct_type.has_member(name)) {
//       report_error(field, "duplicate field '" + name + "'");
//       return false;
//     }

//     if (!field->type) {
//       report_error(field, "field '" + name + "' has no type");
//       return false;
//     }

//     TypeId field_type = resolve_type(field->type);

//     if (!field_type.is_valid()) {
//       return false;
//       return false;
//     }

//     semantic.set_type(field->type, field_type);
//     struct_type.add_member(name, field_type);
//   }

//   return true;
// }
// } // namespace celestia::semantic