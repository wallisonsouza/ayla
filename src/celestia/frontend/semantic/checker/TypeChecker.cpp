// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"
// #include "debug/Trace.hpp"
// #include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
// #include "celestia/frontend/ast/declaration/ImportDeclaration.hpp"
// #include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
// #include "celestia/frontend/ast/declaration/VariableDeclaration.hpp"
// #include "celestia/frontend/ast/expression/ArrayLiteral.hpp"
// #include "celestia/frontend/ast/expression/BinaryExpression.hpp"
// #include "celestia/frontend/ast/expression/BoolLiteral.hpp"
// #include "celestia/frontend/ast/expression/IfExpression.hpp"
// #include "celestia/frontend/ast/expression/NumberLiteral.hpp"
// #include "celestia/frontend/ast/expression/StringLiteral.hpp"
// #include "celestia/frontend/ast/expression/StructLiteral.hpp"
// #include "celestia/frontend/ast/patterns/NamedPatternNode.hpp"
// #include "celestia/frontend/ast/statements/ReturnStatementNode.hpp"

// namespace celestia::semantic {

// TypeChecker::TypeChecker(SemanticContext &context) : context(context), type_system(context.get_env()) {}

// TypeId TypeChecker::check(ast::Node *node, ExpectedType expected) {
//   if (!node) {
//     debug::Trace::log(debug::Category::TypeChecker, "check: null node");
//     return TypeId::invalid();
//   }

//   debug::Trace::log(
//       debug::Category::TypeChecker,
//       "Checking {}{}",
//       ast::node_kind_name(node->kind),
//       expected.is_valid() ? std::format(" (expected {})", describe_type(expected.type)) : "");

//   TypeId result = [&]() -> TypeId {
//     switch (node->kind) {
//     case ast::NodeKind::Root: return check_root(static_cast<ast::RootNode *>(node));
//     case ast::NodeKind::ModuleDeclaration: return check_module_declaration(static_cast<ast::ModuleDeclaration *>(node));
//     case ast::NodeKind::ImportDeclaration: return check_import_declaration(static_cast<ast::ImportDeclaration *>(node));
//     case ast::NodeKind::VariableDeclaration: return check_variable_declaration(static_cast<ast::VariableDeclaration *>(node));
//     case ast::NodeKind::FunctionDeclaration: return check_function_declaration(static_cast<ast::FunctionDeclaration *>(node));
//     case ast::NodeKind::StructDeclaration: return check_struct_declaration(static_cast<ast::StructDeclaration *>(node));
//     case ast::NodeKind::ModuleInitDeclaration: return check_module_init_declaration(static_cast<ast::ModuleInitDeclaration *>(node));
//     case ast::NodeKind::ReturnStatement: return check_return_statement(static_cast<ast::ReturnStatement *>(node));
//     case ast::NodeKind::NumberLiteral: return check_number_literal(static_cast<ast::NumberLiteral *>(node), expected);
//     case ast::NodeKind::StringLiteral: return check_string_literal(static_cast<ast::StringLiteral *>(node), expected);
//     case ast::NodeKind::BooleanLiteral: return check_boolean_literal(static_cast<ast::BoolLiteral *>(node), expected);
//     case ast::NodeKind::ArrayLiteral: return check_array_literal(static_cast<ast::ArrayLiteral *>(node), expected);
//     case ast::NodeKind::StructLiteral: return check_struct_literal(static_cast<ast::StructLiteral *>(node), expected);
//     case ast::NodeKind::NamedPattern: return check_name_pattern(static_cast<ast::NamedPattern *>(node), expected);
//     case ast::NodeKind::BlockExpression: return check_block_expression(static_cast<ast::BlockExpression *>(node), expected);
//     case ast::NodeKind::IfExpression: return check_if_expression(static_cast<ast::IfExpression *>(node), expected);
//     case ast::NodeKind::BinaryExpression: return check_binary_expression(static_cast<ast::BinaryExpression *>(node), expected);
//     default:
//       internal_error("unsupported node in type checker: " + std::string(ast::node_kind_name(node->kind)));
//     }
//   }();

//   if (result.is_valid()) {
//     debug::Trace::log(debug::Category::TypeChecker, "Checked {} -> {}", ast::node_kind_name(node->kind), describe_type(result));
//   } else {
//     debug::Trace::log(debug::Category::TypeChecker, "Checked {} -> Invalid", ast::node_kind_name(node->kind));
//   }

//   return result;
// }

// std::string TypeChecker::describe_type(TypeId type_id) const {
//   if (!type_id.is_valid()) return "Invalid";

//   const auto &env = context.get_env();
//   const auto &type = env.types.get(type_id);

//   switch (type.kind) {
//   case TypeKind::Primitive:
//     return type.to_string();

//   case TypeKind::Never:
//     return "Never";

//   case TypeKind::Struct: {
//     const auto &struct_type = static_cast<const StructType &>(type);
//     return env.symbols.get(struct_type.symbol).name;
//   }

//   case TypeKind::Generic: {
//     const auto &generic_type = static_cast<const GenericDeclarationType &>(type);
//     return env.symbols.get(generic_type.symbol).name;
//   }

//   case TypeKind::GenericInstance: {
//     const auto &instance = static_cast<const GenericInstanceType &>(type);
//     std::string result = describe_type(instance.constructor) + "<";

//     for (size_t i = 0; i < instance.arguments.size(); ++i) {
//       if (i != 0) result += ", ";
//       result += describe_type(instance.arguments[i]);
//     }

//     result += ">";
//     return result;
//   }

//   case TypeKind::Function:
//     return "Function";

//   case TypeKind::Object:
//     return "Object";

//   case TypeKind::Unknown:
//   case TypeKind::GenericDefinition:
//     return type.to_string();
//   }

//   return "Invalid";
// }

// void TypeChecker::report_error(ast::Node *node, std::string message) {
//   checker::diagnostics::report_invalid_type(context, node ? node->slice : SourceSlice::EMPTY, std::move(message));
// }

// } // namespace celestia::semantic