#include "celestia/frontend/semantic/resolver/Resolver.hpp"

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
          // The variant is resolved by the TypeChecker against the scrutinee
          // type. At this stage only resolve nested binding patterns.
          for (const auto argument : node.arguments)
            resolve_pattern(argument);
        } else if constexpr (std::is_same_v<T, hir::SelfPattern>) {
          set_owner(node.symbol);
        }
      },
      pattern);
}

} // namespace celestia::semantic
