#include "celestia/frontend/semantic/resolver/Resolver.hpp"

#include <type_traits>
#include <variant>

namespace celestia::semantic {

void Resolver::resolve_statement(hir::StmtId id) {
  if (!id.is_valid()) return;

  auto &statement = hir_.statements.get(id);
  std::visit(
      [this](auto &node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
          resolve_expression(node.expression);
        else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
          resolve_expression(node.value);
      },
      statement);
}

} // namespace celestia::semantic
