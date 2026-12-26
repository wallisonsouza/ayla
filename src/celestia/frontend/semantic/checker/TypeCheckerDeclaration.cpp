#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include "debug/Trace.hpp"
namespace celestia::semantic {

TypeId TypeChecker::check_variable(hir::VariableDeclaration &node) {
  TypeId declared = check_pattern(node.pattern, ExpectedType::none());

  if (node.initializer.is_valid()) {
    ExpectedType expected = declared.is_valid() ? ExpectedType{declared, node.info.slice} : ExpectedType::none();

    TypeId actual = check_expression(node.initializer, expected);
    if (!actual.is_valid()) return TypeId::invalid();

    if (!declared.is_valid()) declared = actual;

  } else if (!declared.is_valid()) {
    diagnostics::report_cannot_infer(context, node.info.slice);
    return TypeId::invalid();
  }

  // The pattern has already been validated. Only propagate the inferred type;
  // do not check it again, since that would resolve annotations and diagnostics twice.
  bind_pattern(node.pattern, declared);

  debug::Trace::log(debug::Category::TypeChecker, "Variable declaration : {}", diagnostics::describe_type(context, declared));

  return context.get_env().builtins.void_type;
}

void TypeChecker::register_generic_parameters(std::vector<hir::GenericParameter> &parameters) {
  for (auto &parameter : parameters) {
    if (!parameter.symbol.is_valid()) continue;
    parameter.type = context.get_env().types.get_or_create_generic(parameter.symbol, 0);
    context.get_env().symbols.get(parameter.symbol).type = parameter.type;
    for (auto constraint : parameter.constraints) resolve_type(constraint);
  }
}

TypeId TypeChecker::make_function_type(hir::FunctionDeclaration &node) {
  register_generic_parameters(node.generic_parameters);
  if (!node.symbol.is_valid()) {

    diagnostics::report_invalid_type(context, node.info.slice, "function declaration has no symbol");
    return TypeId::invalid();
  }

  auto type_id = context.get_env().types.get_or_create(node.symbol, TypeKind::Function);
  auto &base = context.get_env().types.get(type_id);
  if (base.kind != TypeKind::Function) {
    diagnostics::report_invalid_type(context, node.info.slice, "function symbol is associated with a non-function type");
    return TypeId::invalid();
  }

  auto &function = static_cast<FunctionType &>(base);
  function.generic_parameters.clear();
  for (const auto &parameter : node.generic_parameters) {
    if (!parameter.type.is_valid()) return TypeId::invalid();
    function.generic_parameters.push_back(parameter.type);
  }
  function.params.clear();

  for (auto parameter : node.parameters) {
    TypeId parameter_type = check_pattern(parameter, ExpectedType::none());
    if (!parameter_type.is_valid()) {
      diagnostics::report_invalid_type(context, node.info.slice, "could not determine function parameter type");
      return TypeId::invalid();
    }
    function.params.push_back(parameter_type);
  }

  if (node.return_type.is_valid()) {
    function.return_type = resolve_type(node.return_type);
    if (!function.return_type.is_valid()) return TypeId::invalid();
    function.return_state = ReturnTypeState::Explicit;
  } else {
    function.return_type = TypeId::invalid();
    function.return_state = ReturnTypeState::Pending;
  }

  node.type = type_id;
  context.get_env().symbols.get(node.symbol).type = type_id;
  return type_id;
}

TypeId TypeChecker::check_function(hir::FunctionDeclaration &node) {
  debug::Trace::header(debug::Category::TypeChecker, "Function '{}'", node.name.text);
  TypeId function_id = make_function_type(node);
  if (!function_id.is_valid()) return TypeId::invalid();

  auto &function = static_cast<FunctionType &>(context.get_env().types.get(function_id));
  function_stack.push_back(function_id);
  FlowResult flow;
  if (node.body.is_valid()) {
    check_expression(node.body);
    flow = analyze_flow_expression(node.body);
  }
  function_stack.pop_back();

  if (function.return_state == ReturnTypeState::Pending) {
    function.return_type = context.get_env().builtins.void_type;
    function.return_state = ReturnTypeState::Inferred;
  }
  if (flow.falls_through && function.return_type.is_valid() && function.return_type != context.get_env().builtins.void_type) {

    const SourceSlice incomplete_path_slice = flow.missing_return_slice.end.offset > flow.missing_return_slice.begin.offset
                                                   ? flow.missing_return_slice
                                                   : node.name.info.slice;
    diagnostics::report_missing_return(context, node.name.info.slice, incomplete_path_slice, node.symbol);
  }

  debug::Trace::log(debug::Category::TypeChecker, "Function '{}' -> ({}) -> {}", node.name.text, function.params.size(), diagnostics::describe_type(context, function.return_type));
  return function_id;
}

TypeId TypeChecker::make_struct_type(hir::StructDeclaration &node) {
  register_generic_parameters(node.generic_parameters);
  if (!node.symbol.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "struct declaration has no symbol");
    return TypeId::invalid();
  }

  TypeId type_id = context.get_env().types.get_or_create(node.symbol, TypeKind::Struct);
  auto &base = context.get_env().types.get(type_id);
  if (base.kind != TypeKind::Struct) return TypeId::invalid();

  node.type = type_id;
  context.get_env().symbols.get(node.symbol).type = type_id;
  auto &structure = static_cast<StructType &>(base);
  structure.members.clear();
  structure.member_lookup.clear();

  for (const auto &field : node.fields) {
    TypeId field_type = resolve_type(field.type_expression);
    if (!field_type.is_valid()) return TypeId::invalid();
    if (structure.has_member(field.name.text)) {
      diagnostics::report_invalid_type(context, field.info.slice, "duplicate struct field '" + field.name.text + "'");
      return TypeId::invalid();
    }
    structure.add_member(field.name.text, field_type);
    if (field.symbol.is_valid()) context.get_env().symbols.get(field.symbol).type = field_type;
  }

  for (auto composition_id : node.compositions) {
    TypeId composition = resolve_type(composition_id);
    if (!composition.is_valid()) return TypeId::invalid();
    const auto &composed = context.get_env().types.get(composition);
    if (composed.kind != TypeKind::Struct) {
      diagnostics::report_invalid_type(context, node.info.slice, "struct composition must refer to a struct type");
      return TypeId::invalid();
    }
    const auto &parent = static_cast<const StructType &>(composed);
    for (const auto &member : parent.members) {
      if (structure.has_member(member.name)) {
        diagnostics::report_invalid_type(context, node.info.slice, "duplicate field '" + member.name + "'");
        return TypeId::invalid();
      }
      structure.add_member(member.name, member.type);
    }
  }
  return type_id;
}

TypeId TypeChecker::check_struct(hir::StructDeclaration &node) { return make_struct_type(node); }

TypeId TypeChecker::check_enum(hir::EnumDeclaration &node) {
  register_generic_parameters(node.generic_parameters);

  if (!node.symbol.is_valid()) return TypeId::invalid();

  TypeId type_id = context.get_env().types.get_or_create(node.symbol, TypeKind::Enum);

  if (!type_id.is_valid()) return TypeId::invalid();

  node.type = type_id;
  context.get_env().symbols.get(node.symbol).type = type_id;

  auto &enum_type = static_cast<EnumType &>(context.get_env().types.get(type_id));

  enum_type.variants.clear();
  enum_type.variant_lookup.clear();

  for (auto &variant : node.variants) {
    if (enum_type.has_variant(variant.name.text)) {
      // report_duplicate_enum_variant(variant);
      return TypeId::invalid();
    }

    std::vector<TypeId> payload_types;

    for (auto payload : variant.payload) {
      TypeId payload_type = resolve_type(payload);

      if (!payload_type.is_valid()) return TypeId::invalid();

      payload_types.push_back(payload_type);
    }

    if (variant.symbol.is_valid()) context.get_env().symbols.get(variant.symbol).type = type_id;

    enum_type.add_variant({
        .name = variant.name.text,
        .symbol = variant.symbol,
        .payload = std::move(payload_types),
    });
  }

  return type_id;
}
} // namespace celestia::semantic
