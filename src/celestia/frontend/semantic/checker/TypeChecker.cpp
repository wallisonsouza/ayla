#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/module/Module.hpp"
#include "debug/Trace.hpp"

#include <type_traits>
#include <variant>

namespace celestia::semantic {

TypeChecker::TypeChecker(SemanticContext &context) : context(context), hir_(*context.unit.hir), flow_analyzer(context) {}

TypeId TypeChecker::current_function() const { return function_stack.empty() ? TypeId::invalid() : function_stack.back(); }

void TypeChecker::check_root() {
  debug::Trace::header(debug::Category::TypeChecker, "Starting type checking ({} root modules)", hir_.root_modules.size());
  for (const auto module : hir_.root_modules) {
    if (module.is_valid()) check_declaration(module);
  }
}

TypeId TypeChecker::check_declaration(hir::DeclId id) {
  if (!id.is_valid() || hir_.is_invalid(id)) return TypeId::invalid();

  return std::visit(
      [this](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::ModuleDeclaration>) {

          return check_module(node);
        } else if constexpr (std::is_same_v<T, hir::VariableDeclaration>) {

          return check_variable(node);
        } else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
          return check_function(node);
        } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {

          return node.type;
        } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {

          return node.type;
        } else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>) {
          if (node.body.is_valid()) check_expression(node.body);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::ImportDeclaration>) {
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
          // A capability receiver is an abstract Self type. Reuse the
          // capability symbol as the identity of this generic parameter.
          const TypeId self_type = node.symbol.is_valid()
              ? context.get_env().types.get_or_create_generic_parameter(node.symbol)
              : TypeId::invalid();
          if (self_type.is_valid()) implementation_target_stack.push_back(self_type);
          for (auto member : node.members) check_declaration(member);
          if (self_type.is_valid()) implementation_target_stack.pop_back();
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
          const TypeId target_type = resolve_type(node.target);
          resolve_type(node.capability);
          if (target_type.is_valid()) implementation_target_stack.push_back(target_type);
          for (auto member : node.members) check_declaration(member);
          if (target_type.is_valid()) implementation_target_stack.pop_back();
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
          return context.get_env().builtins.void_type;
        } else {
          return TypeId::invalid();
        }
      },
      hir_.declarations.get(id));
}

void TypeChecker::check_types(const std::vector<hir::DeclId> &declarations) {
  for (const auto id : declarations) {
    if (!id.is_valid() || hir_.is_invalid(id)) continue;

    std::visit(
        [this](auto &node) {
          using T = std::decay_t<decltype(node)>;

          if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
            check_function_type(node);
          } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
            check_struct_type(node);
          } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
            check_enum_type(node);
          } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
            // Signatures declared in a capability use its abstract Self type.
            const TypeId self_type = node.symbol.is_valid()
                ? context.get_env().types.get_or_create_generic_parameter(node.symbol)
                : TypeId::invalid();
            if (self_type.is_valid()) implementation_target_stack.push_back(self_type);
            check_types(node.members);
            if (self_type.is_valid()) implementation_target_stack.pop_back();
          } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
            const TypeId target_type = resolve_type(node.target);
            resolve_type(node.capability);
            if (target_type.is_valid()) implementation_target_stack.push_back(target_type);
            check_types(node.members);
            if (target_type.is_valid()) implementation_target_stack.pop_back();
          }
        },
        hir_.declarations.get(id));
  }
}

void TypeChecker::check_declarations(const std::vector<hir::DeclId> &declarations) {
  for (const auto id : declarations) {
    if (!id.is_valid() || hir_.is_invalid(id)) continue;
    check_declaration(id);
  }
}

TypeId TypeChecker::check_module(hir::ModuleDeclaration &node) {
  // Pass 1: make every nominal type and function symbol available.
  declare_types(node.declarations);

  // Pass 2: resolve all type definitions and function signatures.
  check_types(node.declarations);

  // Pass 3: check function bodies, initializers and module-level code.
  check_declarations(node.declarations);

  if (node.module.is_valid()) { context.get_env().modules.get(node.module).add_state(module::ModuleState::Checked); }

  return context.get_env().builtins.void_type;
}

} // namespace celestia::semantic
