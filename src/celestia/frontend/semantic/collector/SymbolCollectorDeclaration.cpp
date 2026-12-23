#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"

#include "debug/Trace.hpp"

namespace celestia::semantic {

void SymbolCollector::collect_generic_parameters(
    std::vector<hir::GenericParameter> &parameters) {
  for (auto &parameter : parameters) {
    parameter.symbol = declare_symbol(parameter.name.text,
                                      SymbolKind::GenericParameter,
                                      Visibility::Private,
                                      parameter.name.info.slice);
    if (parameter.symbol.is_valid()) {
      debug::Trace::log(debug::Category::SymbolCollector,
                        "GenericParameter '{}' -> symbol {}",
                        parameter.name.text, parameter.symbol.index());
    }
  }
}

void SymbolCollector::collect_function(hir::FunctionDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Function,
                               declaration_visibility(node.modifiers),
                               node.name.info.slice);
  if (!node.symbol.is_valid())
    return;

  const auto scope = enter_scope(core::ScopeKind::Function);
  if (!scope.is_valid())
    return;
  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector,
                    "Function '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (const auto parameter : node.parameters)
    collect_pattern(parameter, SymbolKind::Parameter);

  collect_expression(node.body);
  context.stack.pop();
}

void SymbolCollector::collect_variable(hir::VariableDeclaration &node) {
  collect_pattern(node.pattern, SymbolKind::Variable);
  collect_expression(node.initializer);
}

void SymbolCollector::collect_struct(hir::StructDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Struct,
                               declaration_visibility(node.modifiers),
                               node.name.info.slice);
  if (!node.symbol.is_valid())
    return;

  const auto scope = enter_scope(core::ScopeKind::Struct);
  if (!scope.is_valid())
    return;
  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector,
                    "Struct '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (auto &field : node.fields) {
    field.symbol = declare_symbol(field.name.text, SymbolKind::Field,
                                  Visibility::Private, field.name.info.slice);
    if (field.symbol.is_valid()) {
      debug::Trace::log(debug::Category::SymbolCollector,
                        "Field '{}' -> symbol {}", field.name.text,
                        field.symbol.index());
    }
  }

  context.stack.pop();
}

void SymbolCollector::collect_enum(hir::EnumDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Enum,
                               declaration_visibility(node.modifiers),
                               node.name.info.slice);
  if (!node.symbol.is_valid())
    return;

  const auto scope = enter_scope(core::ScopeKind::Enum);
  if (!scope.is_valid())
    return;
  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector,
                    "Enum '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);

  for (auto &variant : node.variants) {
    variant.symbol = declare_symbol(variant.name.text, SymbolKind::EnumVariant,
                                    Visibility::Private,
                                    variant.name.info.slice);
    if (variant.symbol.is_valid()) {
      debug::Trace::log(debug::Category::SymbolCollector,
                        "Variant '{}' -> symbol {}", variant.name.text,
                        variant.symbol.index());
    }
  }

  context.stack.pop();
}

void SymbolCollector::collect_capability(hir::CapabilityDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Capability,
                               declaration_visibility(node.modifiers),
                               node.name.info.slice);
  if (!node.symbol.is_valid())
    return;

  const auto scope = enter_scope(core::ScopeKind::Capability);
  if (!scope.is_valid())
    return;
  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector,
                    "Capability '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);
  for (const auto member : node.members)
    collect_declaration(member);

  context.stack.pop();
}

void SymbolCollector::collect_implementation(
    hir::ImplementationDeclaration &node) {
  const auto scope = enter_scope(core::ScopeKind::Impl);
  if (!scope.is_valid())
    return;
  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector,
                    "Impl (scope {})", scope.index());

  collect_generic_parameters(node.generic_parameters);
  for (const auto member : node.members)
    collect_declaration(member);

  context.stack.pop();
}

void SymbolCollector::collect_type(hir::TypeDeclaration &node) {
  node.symbol = declare_symbol(node.name.text, SymbolKind::Type,
                               declaration_visibility(node.modifiers),
                               node.name.info.slice);
  if (!node.symbol.is_valid())
    return;

  const auto scope = enter_scope(core::ScopeKind::Type);
  if (!scope.is_valid())
    return;
  node.scope = scope;

  debug::Trace::log(debug::Category::SymbolCollector,
                    "Type '{}' (scope {})", node.name.text, scope.index());

  collect_generic_parameters(node.generic_parameters);
  context.stack.pop();
}

void SymbolCollector::collect_module_init(hir::ModuleInitDeclaration &node) {
  collect_expression(node.body);
}

} // namespace celestia::semantic
