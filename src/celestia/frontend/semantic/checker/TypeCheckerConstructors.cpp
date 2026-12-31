#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/checker/TypeCheckerDiagnostic.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"

namespace celestia::semantic {

void TypeChecker::declare_types(const std::vector<hir::DeclId> &declarations) {
  for (const auto id : declarations) {
    if (!id.is_valid() || hir_.is_invalid(id)) continue;

    std::visit(
        [this](auto &node) {
          using T = std::decay_t<decltype(node)>;

          if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
            declare_function_type(node);
          } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
            declare_struct_type(node);
          } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
            declare_enum_type(node);
          } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
            // declare_generic_type(node);
          } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
            declare_capability_type(node);
            declare_types(node.members);
          } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
            declare_types(node.members);
          }
        },
        hir_.declarations.get(id));
  }
}

void TypeChecker::declare_function_type(hir::FunctionDeclaration &node) {
  if (!node.symbol.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "function declaration has no symbol");
    return;
  }

  auto &env = context.get_env();
  auto &types = env.types;
  const TypeId definition = node.generic_parameters.empty() ? types.get_or_create(node.symbol, TypeKind::Function) : types.get_or_create_definition(node.symbol, TypeKind::Function);

  node.type = declare_generic_type(node.symbol, definition, node.generic_parameters, node.info.slice);
  if (node.type.is_valid()) env.symbols.get(node.symbol).type = node.type;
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

void TypeChecker::declare_capability_type(hir::CapabilityDeclaration &node) {
  if (!node.symbol.is_valid()) {
    diagnostics::report_invalid_type(context, node.info.slice, "capability declaration has no symbol");
    return;
  }

  auto &env = context.get_env();
  auto &types = env.types;
  const TypeId definition = node.generic_parameters.empty()
                                ? types.get_or_create(node.symbol, TypeKind::Capability)
                                : types.get_or_create_definition(node.symbol, TypeKind::Capability);
  node.type = declare_generic_type(node.symbol, definition, node.generic_parameters, node.info.slice);
  if (node.type.is_valid()) env.symbols.get(node.symbol).type = node.type;
}

} // namespace celestia::semantic
