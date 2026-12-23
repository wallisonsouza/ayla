

// #include "celestia/frontend/ast/NodeCast.hpp"
// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"
// #include "debug/Trace.hpp"

// namespace celestia::semantic {

// TypeId TypeChecker::resolve_type(ast::Type *node) {
//   assert(node);

//   debug::Trace::log(debug::Category::TypeChecker, "Resolving type node {}", ast::node_kind_name(node->kind));

//   TypeId type = TypeId::invalid();

//   switch (node->kind) {

//   case ast::NodeKind::NamedType: type = resolve_named_type(ast::as<ast::NamedType>(node)); break;

//   case ast::NodeKind::GenericType: type = resolve_generic_type(ast::as<ast::GenericType>(node)); break;

//   default: internal_error("unsupported type node: " + std::string(ast::node_kind_name(node->kind)));
//   }

//   if (type.is_valid()) {
//     context.unit.semantic.set_type(node, type);
//     debug::Trace::log(debug::Category::TypeChecker, "Resolved type node {} -> {}", ast::node_kind_name(node->kind), describe_type(type));
//   } else {
//     debug::Trace::log(debug::Category::TypeChecker, "Failed to resolve type node {}", ast::node_kind_name(node->kind));
//   }

//   return type;
// }

// TypeId TypeChecker::resolve_pattern_type(ast::PatternNode *pattern) {
//   assert(pattern);

//   switch (pattern->kind) {

//   case ast::NodeKind::NamedPattern: {
//     auto *named = ast::as<ast::NamedPattern>(pattern);

//     if (!named->type_annotation) return TypeId::invalid();

//     return resolve_type(named->type_annotation);
//   }

//   default:
//     internal_error("unsupported pattern kind in type resolution");
//     // futuramente:
//     // EnumVariantPattern
//     // StructPattern
//   }
// }

// TypeId TypeChecker::resolve_generic_type(ast::GenericType *node) {

//   if (!node || !node->name) return TypeId::invalid();

//   // Resolver already resolved the generic name.
//   SymbolId symbol = context.unit.semantic.symbol(node);

//   if (!symbol.is_valid()) {
//     internal_error("generic type node has no resolved constructor symbol");
//     return TypeId::invalid();
//   }

//   TypeId constructor = context.get_env().symbols.get(symbol).type;

//   if (!constructor.is_valid()) {
//     internal_error("generic constructor symbol has no registered type");
//     return TypeId::invalid();
//   }

//   const auto &constructor_type = context.get_env().types.get(constructor);

//   if (constructor_type.kind != TypeKind::Generic) {
//     report_error(node, "type is not a generic type");
//     return TypeId::invalid();
//   }

//   const auto &generic = static_cast<const GenericDeclarationType &>(constructor_type);

//   debug::Trace::log(debug::Category::TypeChecker, "Resolving generic type with {} argument(s), expected {}", node->arguments.size(), generic.arity);

//   if (node->arguments.size() != generic.arity) {
//     report_error(node, "wrong number of generic type arguments");
//     return TypeId::invalid();
//   }

//   std::vector<TypeId> arguments;

//   for (auto *argument : node->arguments) {

//     if (!argument) {
//       internal_error("null generic argument in AST");
//       return TypeId::invalid();
//     }

//     TypeId argument_type = infer(argument);

//     if (!argument_type.is_valid()) {
//       return TypeId::invalid();

//     }

//     arguments.push_back(argument_type);
//   }

//   TypeId type = context.get_env().types.get_or_create_generic_instance(constructor, arguments);

//   if (!type.is_valid()) {
//     internal_error("failed to create generic type instance after validating its arguments");
//   }
//   return type;
// }

// TypeId TypeChecker::resolve_named_type(ast::NamedType *node) {

//   if (!node) return TypeId::invalid();

//   SymbolId symbol_id = context.unit.semantic.symbol(node);

//   if (!symbol_id.is_valid()) {

//     internal_error("named type node has no resolved symbol");
//   }

//   auto &symbol = context.get_env().symbols.get(symbol_id);

//   if (!symbol.type.is_valid()) {

//     internal_error("resolved type symbol has no TypeId");
//   }

//   return symbol.type;
// }

// } // namespace celestia::semantic