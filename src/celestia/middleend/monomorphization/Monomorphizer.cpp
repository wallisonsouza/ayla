#include "celestia/middleend/monomorphization/Monomorphizer.hpp"

#include <algorithm>
#include <type_traits>

namespace celestia::monomorphization {

namespace {

semantic::SymbolId generic_function_symbol(const hir::HIR &program, hir::ExprId expression) {
  if (!expression.is_valid()) return semantic::SymbolId::invalid();

  const auto &node = program.expressions.get(expression);
  if (const auto *identifier = std::get_if<hir::IdentifierExpression>(&node)) {
    return identifier->symbol;
  }

  return semantic::SymbolId::invalid();
}

semantic::TypeId resolved_type(const hir::HIR &program, hir::TypeExprId expression) {
  if (!expression.is_valid()) return semantic::TypeId::invalid();

  return std::visit([](const auto &node) { return node.type; }, program.types.get(expression));
}

bool same_instantiation(const hir::GenericInstantiation &lhs,
                        semantic::SymbolId function,
                        const std::vector<semantic::TypeId> &arguments) {
  return lhs.function == function && lhs.arguments == arguments;
}

} // namespace

void Monomorphizer::collect(hir::HIR &program) const {
  program.generic_instantiations.clear();

  // Type checking has already resolved the explicit type arguments. Walking
  // the expression arena also finds applications nested in blocks and calls.
  for (std::size_t index = 0; index < program.expressions.size(); ++index) {
    const auto expression_id = hir::ExprId{static_cast<uint32_t>(index)};
    const auto &expression = program.expressions.get(expression_id);
    const auto *application = std::get_if<hir::GenericApplicationExpression>(&expression);
    if (!application) continue;

    const auto function = generic_function_symbol(program, application->expression);
    if (!function.is_valid()) continue;

    std::vector<semantic::TypeId> arguments;
    arguments.reserve(application->arguments.size());

    bool complete = true;
    for (const auto argument : application->arguments) {
      const auto type = resolved_type(program, argument);
      if (!type.is_valid()) {
        complete = false;
        break;
      }
      arguments.push_back(type);
    }

    if (!complete || arguments.empty()) continue;

    const auto existing = std::find_if(
        program.generic_instantiations.begin(), program.generic_instantiations.end(),
        [&](const auto &entry) { return same_instantiation(entry, function, arguments); });

    if (existing == program.generic_instantiations.end()) {
      program.generic_instantiations.push_back({.function = function, .arguments = std::move(arguments)});
    }
  }
}

} // namespace celestia::monomorphization
