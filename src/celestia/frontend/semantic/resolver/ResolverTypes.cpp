#include "celestia/frontend/semantic/resolver/Resolver.hpp"

#include <type_traits>
#include <variant>
namespace celestia::semantic {

void Resolver::resolve_type(hir::TypeExprId id) {
  if (!id.is_valid()) return;

  auto &type = hir_.types.get(id);
  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::NamedType>) {
          node.symbol = require_symbol(node.path, stack.current());
          if (node.symbol.is_valid()) {}
        } else if constexpr (std::is_same_v<T, hir::GenericType>) {
          node.symbol = require_symbol(node.path, stack.current());
          if (node.symbol.is_valid()) {}
          for (const auto argument : node.arguments) resolve_type(argument);
        } else if constexpr (std::is_same_v<T, hir::ReferenceType>) {
          resolve_type(node.target);
        } else if constexpr (std::is_same_v<T, hir::FunctionType>) {
          for (const auto parameter : node.parameters) resolve_type(parameter);
          resolve_type(node.return_type);
        }
      },
      type);
}

} // namespace celestia::semantic
