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
          // NamedPattern introduces a declaration collected earlier. Preserve its
          // owner and report the binding without performing a name lookup.
          set_owner(node.symbol);
          if (node.symbol.is_valid()) {
            // const auto &symbol = context.get_env().symbols.get(node.symbol);
            
          }
          resolve_type(node.annotation);
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          // node.symbol = require_symbol(node.name, stack.current());
          if (node.symbol.is_valid()) {  }
          for (const auto argument : node.arguments) resolve_pattern(argument);
        }
      },
      pattern);
}

} // namespace celestia::semantic
