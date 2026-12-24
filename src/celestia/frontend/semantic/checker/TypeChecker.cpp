#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/module/Module.hpp"
#include "celestia/frontend/semantic/module/ModuleState.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include "debug/Trace.hpp"

#include <algorithm>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

TypeChecker::TypeChecker(SemanticContext &context) : context(context), hir_(*context.unit.hir) {}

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
          debug::Trace::log(debug::Category::TypeChecker, "Checking module '{}'", node.name.text);
          return check_module(node);
        } else if constexpr (std::is_same_v<T, hir::VariableDeclaration>) {
          debug::Trace::log(debug::Category::TypeChecker, "Checking variable declaration");
          return check_variable(node);
        } else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
          return check_function(node);
        } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
          debug::Trace::header(debug::Category::TypeChecker, "Struct '{}'", node.name.text);
          return check_struct(node);
        } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
          debug::Trace::header(debug::Category::TypeChecker, "Enum '{}'", node.name.text);
          return check_enum(node);
        } else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>) {
          if (node.body.is_valid()) check_expression(node.body);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::ImportDeclaration>) {
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
          for (auto member : node.members) check_declaration(member);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
          resolve_type(node.target);
          resolve_type(node.capability);
          for (auto member : node.members) check_declaration(member);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
          if (node.symbol.is_valid() && !node.generic_parameters.empty()) {
            auto type = context.get_env().types.get_or_create_generic(node.symbol, node.generic_parameters.size());
            node.type = type;
            context.get_env().symbols.get(node.symbol).type = type;
          }
          return context.get_env().builtins.void_type;
        } else {
          return TypeId::invalid();
        }
      },
      hir_.declarations.get(id));
}

TypeId TypeChecker::check_module(hir::ModuleDeclaration &node) {
  debug::Trace::header(debug::Category::TypeChecker, "Module '{}': checking declarations", node.name.text);
  // Register nominal types before checking signatures so declarations can refer
  // to structs and enums declared later in the same module.
  for (auto declaration : node.declarations) {
    if (!declaration.is_valid()) continue;
    std::visit(
        [this](auto &decl) {
          using T = std::decay_t<decltype(decl)>;
          if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
            if (decl.symbol.is_valid()) {
              decl.type = context.get_env().types.get_or_create(decl.symbol, TypeKind::Struct);
              context.get_env().symbols.get(decl.symbol).type = decl.type;
            }
          } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
            if (decl.symbol.is_valid()) {
              decl.type = context.get_env().types.get_or_create(decl.symbol, TypeKind::Enum);
              context.get_env().symbols.get(decl.symbol).type = decl.type;
            }
          } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
            register_generic_parameters(decl.generic_parameters);
            if (decl.symbol.is_valid() && !decl.generic_parameters.empty()) {
              decl.type = context.get_env().types.get_or_create_generic(decl.symbol, decl.generic_parameters.size());
              context.get_env().symbols.get(decl.symbol).type = decl.type;
            }
          }
        },
        hir_.declarations.get(declaration));
  }
  // Function signatures are also available before checking any function body,
  // allowing calls to functions declared later in the module.
  for (auto declaration : node.declarations) {
    if (!declaration.is_valid()) continue;
    if (hir_.is_invalid(declaration)) continue;
    if (auto *function = std::get_if<hir::FunctionDeclaration>(&hir_.declarations.get(declaration))) make_function_type(*function);
  }
  for (auto declaration : node.declarations) check_declaration(declaration);
  if (node.module.is_valid()) context.get_env().modules.get(node.module).add_state(ModuleState::Checked);
  debug::Trace::log(debug::Category::TypeChecker, "Module '{}' type checking completed", node.name.text);
  return context.get_env().builtins.void_type;
}

} // namespace celestia::semantic
