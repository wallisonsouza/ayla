#include "celestia/middleend/lowering/Lowering.hpp"

#include <type_traits>
#include <variant>

namespace celestia::lowering {

void Lowering::bind_pattern(hir::PatternId id, ir::ValueId value) {
  if (!id.is_valid() || !value.is_valid()) return;

  const auto &pattern = context_.hir.patterns.get(id);
  std::visit(
      [this, value](const auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          if (node.symbol.is_valid()) context_.values[node.symbol] = value;
        } else if constexpr (std::is_same_v<T, hir::WildcardPattern>) {
          // A wildcard intentionally does not bind the incoming value.
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          // Variant tests and payload extraction belong to match lowering.
        }
      },
      pattern);
}

} // namespace celestia::lowering
