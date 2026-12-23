#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"

#include "debug/Trace.hpp"

namespace celestia::semantic {

void SymbolCollector::collect_pattern(hir::PatternId id, SymbolKind kind) {
  if (!id.is_valid())
    return;

  auto &pattern = hir_.patterns.get(id);
  std::visit([this, kind](auto &node) {
    using T = std::decay_t<decltype(node)>;

    if constexpr (std::is_same_v<T, hir::NamedPattern>) {
      node.symbol = declare_symbol(node.name.text, kind, Visibility::Private,
                                   node.name.info.slice);
      if (node.symbol.is_valid()) {
        debug::Trace::log(
            debug::Category::SymbolCollector,
            "Binding '{}' -> symbol {} (scope {})", node.name.text,
            node.symbol.index(), context.stack.current().index());
      }
    } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
      // The variant name is a reference, not a new binding.
      for (const auto argument : node.arguments)
        collect_pattern(argument, SymbolKind::Variable);
    }
  }, pattern);
}

} // namespace celestia::semantic
