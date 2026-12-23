// #include "celestia/frontend/ast/NodeCast.hpp"
// #include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"
// #include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
// namespace celestia::semantic {

// TypeId TypeChecker::build_type(ast::Node *node) {
//   assert(node);

//   switch (node->kind) {

//   case ast::NodeKind::FunctionDeclaration: return build_function_type(ast::as<ast::FunctionDeclaration>(node));

//   case ast::NodeKind::StructDeclaration:
//     return build_struct_type(ast::as<ast::StructDeclaration>(node));

//     //   case ast::NodeKind::EnumDeclaration: return build_enum_type(ast::as<ast::EnumDeclaration>(node));

//     //   case ast::NodeKind::GenericDeclaration: return build_generic_type(ast::as<ast::GenericDeclaration>(node));

//   default: internal_error("node cannot build a type: " + std::string(ast::node_kind_name(node->kind)));
//   }
// }

// } // namespace celestia::semantic