#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"
namespace celestia::semantic {

void SymbolCollector::collect_pattern(hir::PatternId id, SymbolKind kind) {
  if (!id.is_valid()) return;

  auto &pattern = hir_.patterns.get(id);
  std::visit(
      [this, kind](auto &node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          node.symbol = declare_symbol(node.name.text, kind, false, node.name.info.slice);
          if (node.symbol.is_valid()) {
            
          }
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          // The variant name is a reference, not a new binding.
          for (const auto argument : node.arguments) collect_pattern(argument, SymbolKind::Variable);
        } else if constexpr (std::is_same_v<T, hir::SelfPattern>) {
          node.symbol = declare_symbol("self", SymbolKind::Parameter, false, node.info.slice);
        }
      },
      pattern);
}

} // namespace celestia::semantic
