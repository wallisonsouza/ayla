#include "celestia/frontend/semantic/resolver/Resolver.hpp"

#include <iostream>
#include <type_traits>
#include <variant>
namespace celestia::semantic {

void Resolver::resolve_pattern(hir::PatternId id) {
  if (!id.is_valid()) return;

  auto &pattern = hir_.patterns.get(id);

  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          set_owner(node.symbol);
          resolve_type(node.annotation);

        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {

          std::cout << "aaaaaaaaaaaaaaaaaaaaa" << node.path.get_str();

          // node.symbol = require_symbol(node.path, stack.current());

          for (const auto argument : node.arguments) { resolve_pattern(argument); }
        }
      },
      pattern);
}

} // namespace celestia::semantic
