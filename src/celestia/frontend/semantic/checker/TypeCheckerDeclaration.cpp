#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include <algorithm>
namespace celestia::semantic {

TypeId TypeChecker::check_variable(hir::VariableDeclaration &node) {
  TypeId declared = check_pattern(node.pattern, ExpectedType::none());

  SourceSlice declared_type_slice = node.info.slice;
  if (node.pattern.is_valid()) {
    if (const auto *named = std::get_if<hir::NamedPattern>(&hir_.patterns.get(node.pattern)); named && named->annotation.is_valid()) {
      declared_type_slice = std::visit([](const auto &type_node) { return type_node.info.slice; }, hir_.types.get(named->annotation));
    }
  }

  if (node.initializer.is_valid()) {
    ExpectedType expected = declared.is_valid() ? ExpectedType{declared, declared_type_slice} : ExpectedType::none();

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

  return context.get_env().builtins.void_type;
}

void TypeChecker::declare_function_type(hir::FunctionDeclaration &node) {
  if (!node.symbol.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "function declaration has no symbol");
    return;
  }

  auto &env = context.get_env();
  auto &types = env.types;
  const TypeId definition = node.generic_parameters.empty()
      ? types.get_or_create(node.symbol, TypeKind::Function)
      : types.get_or_create_definition(node.symbol, TypeKind::Function);

  node.type = declare_generic_type(node.symbol, definition, node.generic_parameters, node.info.slice);
  if (node.type.is_valid()) env.symbols.get(node.symbol).type = node.type;
}

TypeId TypeChecker::check_function_type(hir::FunctionDeclaration &node) {
  if (!node.type.is_valid()) return TypeId::invalid();

  auto &types = context.get_env().types;
  TypeId definition = node.type;
  const auto &declared = types.get(node.type);
  if (declared.kind == TypeKind::GenericDefinition) {
    definition = static_cast<const GenericDeclarationType &>(declared).definition;
  }

  if (!definition.is_valid() || types.get(definition).kind != TypeKind::Function) {
    diagnostics::report_invalid_type(context, node.info.slice, "function has an invalid predeclared definition");
    return TypeId::invalid();
  }

  auto &function = static_cast<FunctionType &>(types.get(definition));
  function.params.clear();

  for (auto parameter : node.parameters) {
    const TypeId parameter_type = check_pattern(parameter, ExpectedType::none());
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

  return node.type;
}

TypeId TypeChecker::check_function(hir::FunctionDeclaration &node) {
  if (!node.type.is_valid()) return TypeId::invalid();

  auto &types = context.get_env().types;
  TypeId definition = node.type;
  const auto &declared = types.get(node.type);
  if (declared.kind == TypeKind::GenericDefinition) {
    definition = static_cast<const GenericDeclarationType &>(declared).definition;
  }
  if (!definition.is_valid() || types.get(definition).kind != TypeKind::Function) return TypeId::invalid();

  auto &function = static_cast<FunctionType &>(types.get(definition));
  function_stack.push_back(definition);

  const std::size_t enclosing_loop_depth = loop_depth;
  loop_depth = 0;

  if (function.return_state == ReturnTypeState::Pending && !flow_analyzer.has_value_return(node.body)) {
    function.return_type = context.get_env().builtins.void_type;
    function.return_state = ReturnTypeState::Inferred;
  }

  FlowResult flow;
  if (node.body.is_valid()) {
    check_expression(node.body);
    flow = flow_analyzer.analyze(node.body);
  }
  function_stack.pop_back();
  loop_depth = enclosing_loop_depth;

  if (function.return_state == ReturnTypeState::Pending) {
    function.return_type = context.get_env().builtins.void_type;
    function.return_state = ReturnTypeState::Inferred;
  }
  if (flow.falls_through && function.return_type.is_valid() && function.return_type != context.get_env().builtins.void_type) {
    const SourceSlice incomplete_path_slice =
        flow.missing_return_slice.end.offset > flow.missing_return_slice.begin.offset ? flow.missing_return_slice : node.name.info.slice;
    diagnostics::report_missing_return(context, node.name.info.slice, incomplete_path_slice, node.symbol);
  }

  return node.type;
}

TypeId TypeChecker::check_struct_type(hir::StructDeclaration &node) {
  if (!node.type.is_valid()) return TypeId::invalid();

  auto &env = context.get_env();
  TypeId definition = node.type;
  const auto &declared = env.types.get(node.type);
  if (declared.kind == TypeKind::GenericDefinition) {
    definition = static_cast<const GenericDeclarationType &>(declared).definition;
  }
  if (!definition.is_valid() || env.types.get(definition).kind != TypeKind::Struct) {
    diagnostics::report_invalid_type(context, node.info.slice, "struct has an invalid predeclared definition");
    return TypeId::invalid();
  }

  auto &structure = static_cast<StructType &>(env.types.get(definition));
  structure.members.clear();
  structure.member_lookup.clear();

  for (const auto &field : node.fields) {
    const TypeId field_type = resolve_type(field.type_expression);
    if (!field_type.is_valid()) return TypeId::invalid();

    if (structure.has_member(field.name.text)) {
      diagnostics::report_invalid_type(context, field.info.slice, "duplicate struct field '" + field.name.text + "'");
      return TypeId::invalid();
    }
    structure.add_member(field.name.text, field_type);
    if (field.symbol.is_valid()) env.symbols.get(field.symbol).type = field_type;
  }

  for (const auto composition_id : node.compositions) {
    if (!node.generic_parameters.empty()) {
      diagnostics::report_invalid_type(context, node.info.slice, "generic struct composition is not yet supported");
      return TypeId::invalid();
    }

    const TypeId composition = resolve_type(composition_id);
    if (!composition.is_valid()) return TypeId::invalid();

    const auto &composed = env.types.get(composition);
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

  return node.type;
}

TypeId TypeChecker::check_enum_type(hir::EnumDeclaration &node) {
  if (!node.type.is_valid()) return TypeId::invalid();

  auto &env = context.get_env();
  TypeId definition = node.type;
  const auto &declared = env.types.get(node.type);
  if (declared.kind == TypeKind::GenericDefinition) {
    definition = static_cast<const GenericDeclarationType &>(declared).definition;
  }
  if (!definition.is_valid() || env.types.get(definition).kind != TypeKind::Enum) {
    diagnostics::report_invalid_type(context, node.info.slice, "enum has an invalid predeclared definition");
    return TypeId::invalid();
  }

  auto &enum_type = static_cast<EnumType &>(env.types.get(definition));
  enum_type.variants.clear();
  enum_type.variant_lookup.clear();

  for (auto &variant : node.variants) {
    if (enum_type.has_variant(variant.name.text)) {
      diagnostics::report_invalid_type(context, variant.name.info.slice, "duplicate enum variant '" + variant.name.text + "'");
      return TypeId::invalid();
    }

    std::vector<TypeId> payload_types;
    for (const auto payload : variant.payload) {
      const TypeId payload_type = resolve_type(payload);
      if (!payload_type.is_valid()) return TypeId::invalid();
      payload_types.push_back(payload_type);
    }

    if (variant.symbol.is_valid()) env.symbols.get(variant.symbol).type = node.type;
    enum_type.add_variant({.name = variant.name.text, .symbol = variant.symbol, .payload = std::move(payload_types)});
  }

  return node.type;
}

void TypeChecker::declare_struct_type(hir::StructDeclaration &node) {
  if (!node.symbol.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "struct declaration has no symbol");
    return;
  }

  auto &env = context.get_env();
  auto &types = env.types;

  TypeId definition = node.generic_parameters.empty() ? types.get_or_create(node.symbol, TypeKind::Struct) : types.get_or_create_definition(node.symbol, TypeKind::Struct);

  node.type = declare_generic_type(node.symbol, definition, node.generic_parameters, node.info.slice);

  if (node.type.is_valid()) { env.symbols.get(node.symbol).type = node.type; }
}

void TypeChecker::declare_enum_type(hir::EnumDeclaration &node) {
  if (!node.symbol.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "enum declaration has no symbol");
    return;
  }

  auto &env = context.get_env();
  auto &types = env.types;

  TypeId definition = node.generic_parameters.empty() ? types.get_or_create(node.symbol, TypeKind::Enum) : types.get_or_create_definition(node.symbol, TypeKind::Enum);

  node.type = declare_generic_type(node.symbol, definition, node.generic_parameters, node.info.slice);

  if (node.type.is_valid()) { env.symbols.get(node.symbol).type = node.type; }
}

bool TypeChecker::register_generic_parameters(std::vector<hir::GenericParameter> &parameters, SourceSlice slice) {
  auto &env = context.get_env();
  auto &types = env.types;

  // Register every parameter before resolving constraints, since constraints
  // may refer to parameters declared later in the same generic list.
  for (auto &parameter : parameters) {
    if (!parameter.symbol.is_valid()) {
      diagnostics::report_invalid_type(context, slice, "generic parameter has no symbol");
      return false;
    }
    parameter.type = types.get_or_create_generic_parameter(parameter.symbol);
    if (!parameter.type.is_valid()) return false;
    env.symbols.get(parameter.symbol).type = parameter.type;
  }

  for (auto &parameter : parameters) {
    for (const auto constraint : parameter.constraints) {
      if (!resolve_type(constraint).is_valid()) return false;
    }
  }
  return true;
}

TypeId TypeChecker::declare_generic_type(SymbolId symbol, TypeId definition, std::vector<hir::GenericParameter> &parameters, SourceSlice slice) {
  if (!definition.is_valid()) return TypeId::invalid();
  if (parameters.empty()) return definition;
  if (!register_generic_parameters(parameters, slice)) return TypeId::invalid();

  auto &env = context.get_env();
  auto &types = env.types;
  const TypeId type_id = types.get_or_create_generic(symbol, parameters.size());
  if (!type_id.is_valid()) return TypeId::invalid();

  auto &base = types.get(type_id);
  if (base.kind != TypeKind::GenericDefinition) {
    diagnostics::report_invalid_type(context, slice, "symbol is associated with an incompatible generic declaration");
    return TypeId::invalid();
  }

  auto &generic = static_cast<GenericDeclarationType &>(base);
  generic.definition = definition;
  generic.parameters.clear();
  generic.parameters.reserve(parameters.size());

  for (const auto &parameter : parameters) {
    if (!parameter.type.is_valid()) return TypeId::invalid();
    generic.parameters.push_back(parameter.type);
  }
  return type_id;
}

} // namespace celestia::semantic
