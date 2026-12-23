// #include "celestia/frontend/ast/declaration/FunctionDeclaration.hpp"
// #include "celestia/frontend/semantic/checker/TypeChecker.hpp"
// #include "celestia/frontend/semantic/checker/TypeCheckerDiagnostics.hpp"
// #include "debug/Trace.hpp"

// namespace celestia::semantic {

// TypeId TypeChecker::build_function_type(ast::FunctionDeclaration *node) {
//   assert(node);

//   debug::Trace::header(debug::Category::TypeChecker, "Building function type");
//   debug::Trace::log(debug::Category::TypeChecker, "Parameter count: {}", node->parameters.size());

//   auto &semantic = context.unit.semantic;
//   auto &env = context.get_env();

//   const SymbolId symbol_id = semantic.symbol(node);
//   if (!symbol_id.is_valid()) { internal_error("function declaration has no associated symbol"); }

//   const TypeId function_type_id = env.types.get_or_create(symbol_id, TypeKind::Function);
//   if (!function_type_id.is_valid()) { internal_error("failed to create function type"); }

//   auto &type = env.types.get(function_type_id);
//   if (type.kind != TypeKind::Function) { internal_error("function symbol is associated with a non-function type"); }

//   auto &function_type = static_cast<FunctionType &>(type);
//   if (!build_function_parameters(node, function_type)) return TypeId::invalid();
//   if (!build_function_return_type(node, function_type)) return TypeId::invalid();

//   env.symbols.get(symbol_id).type = function_type_id;
//   debug::Trace::log(debug::Category::TypeChecker, "Function type built: {}, return state={}", describe_type(function_type_id), static_cast<int>(function_type.return_state));
//   return function_type_id;
// }

// bool TypeChecker::build_function_parameters(ast::FunctionDeclaration *node, FunctionType &function_type) {
//   assert(node);

//   auto &semantic = context.unit.semantic;
//   function_type.params.clear();

//   for (auto *parameter : node->parameters) {
//     if (!parameter) { internal_error("null parameter in function declaration"); }

//     const TypeId parameter_type = resolve_pattern_type(parameter);
//     if (!parameter_type.is_valid()) {
//       checker::diagnostics::report_invalid_type(context, parameter->slice, "could not resolve parameter type");
//       return false;
//     }

//     function_type.params.push_back(parameter_type);
//     semantic.set_type(parameter, parameter_type);
//   }

//   return true;
// }

// bool TypeChecker::build_function_return_type(ast::FunctionDeclaration *node, FunctionType &function_type) {
//   assert(node);

//   if (!node->return_type) {
//     debug::Trace::log(debug::Category::TypeChecker, "Function has inferred return type");
//     function_type.return_type = TypeId::invalid();
//     function_type.return_state = ReturnTypeState::Pending;
//     return true;
//   }

//   const TypeId return_type = resolve_type(node->return_type);
//   if (!return_type.is_valid()) {
//     checker::diagnostics::report_invalid_type(context, node->return_type->slice, "could not resolve function return type");
//     return false;
//   }

//   debug::Trace::log(debug::Category::TypeChecker, "Function has explicit return type: {}", describe_type(return_type));
//   function_type.return_type = return_type;
//   function_type.return_state = ReturnTypeState::Explicit;
//   return true;
// }

// } // namespace celestia::semantic