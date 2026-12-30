#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"

namespace celestia::semantic {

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
