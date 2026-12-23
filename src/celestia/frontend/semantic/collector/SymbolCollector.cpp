#include "celestia/frontend/semantic/collector/SymbolCollector.hpp"
#include "celestia/frontend/ast/NodeCast.hpp"
#include "celestia/frontend/ast/declaration/CapabilityDeclaration.hpp"

#include "celestia/frontend/ast/declaration/ImplementationDeclaration.hpp"
#include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
#include "celestia/frontend/ast/declaration/TypeDeclaration.hpp"
#include "celestia/frontend/ast/declaration/VariableDeclaration.hpp"
#include "celestia/frontend/semantic/SemanticContext.hpp"
#include "celestia/frontend/semantic/collector/SymbolCollectorDiagnostics.hpp"
#include "celestia/frontend/semantic/scope/ScopeLookup.hpp"

namespace celestia::semantic {

SymbolCollector::SymbolCollector(SemanticContext &context) : context(context) {}

void SymbolCollector::collect() {
  if (!context.unit.root) return;

  collect_node(context.unit.root);
}

bool SymbolCollector::has_symbol(const std::string &name) const {

  auto scope_id = context.stack.current();

  assert(scope_id.is_valid());

  const auto &scope =context.get_env().scopes.get(scope_id);

  return scope.symbols.contains(name);
}

SymbolId SymbolCollector::declare_symbol(ast::Identifier *name, SymbolKind kind, Visibility visibility, ast::Node *node) {
  assert(name);

  const auto text = name->get_str();
  const auto scope_id = context.stack.current();

  assert(scope_id.is_valid());

  auto existing = ScopeLookup::find_local(context.get_env(), scope_id, text);

  if (existing.is_valid()) {
    collector::diagnostics::report_redeclaration(context, existing, name->slice);

    return SymbolId::invalid();
  }

  auto symbol_id =context.get_env().symbols.create_symbol(text, kind, visibility, false, node);

  assert(symbol_id.is_valid());

  auto &scope =context.get_env().scopes.get(scope_id);

  const bool inserted = scope.symbols.insert(text, symbol_id);
  assert(inserted);

  if (node) { context.unit.semantic.set_symbol(node, symbol_id); }

  return symbol_id;
}

ScopeId SymbolCollector::enter_scope(core::ScopeKind kind, ast::Node *node) {

  auto parent = context.stack.current();

  auto scope =context.get_env().scopes.create_scope(kind, parent);

  if (!scope.is_valid()) return ScopeId::invalid();

  // if (node) context.unit.semantic.set_scope(node, scope);

  context.stack.push(scope);

  return scope;
}

void SymbolCollector::collect_root(ast::RootNode *node) {
  if (!node) return;

  for (auto *module : node->modules) {
    if (module) collect_node(module);
  }
}

void SymbolCollector::collect_module_init(ast::ModuleInitDeclaration *node) {

  if (!node || !node->body) return;

  for (auto *item : node->body->items) {

    if (!item) continue;
  }

  // context.unit.semantic.set_scope(node, context.stack.current());

  collect_node(node->body);
}

void SymbolCollector::collect_node(ast::Node *node) {

  if (!node) return;

  switch (node->kind) {

  case ast::NodeKind::Root: collect_root(ast::as<ast::RootNode>(node)); break;

  case ast::NodeKind::ModuleDeclaration: collect_module(ast::as<ast::ModuleDeclaration>(node)); break;

  case ast::NodeKind::StructDeclaration: collect_struct_declaration(ast::as<ast::StructDeclaration>(node)); break;

  case ast::NodeKind::FunctionDeclaration: collect_function_declaration(ast::as<ast::FunctionDeclaration>(node)); break;

  case ast::NodeKind::VariableDeclaration: collect_variable_declaration(ast::as<ast::VariableDeclaration>(node)); break;

  case ast::NodeKind::BlockExpression: collect_block_expression(ast::as<ast::BlockExpression>(node)); break;

  case ast::NodeKind::ModuleInitDeclaration: collect_module_init(ast::as<ast::ModuleInitDeclaration>(node)); break;

  case ast::NodeKind::TypeDeclaration: collect_type_declaration(ast::as<ast::TypeDeclaration>(node)); break;

  case ast::NodeKind::FieldDeclaration: collect_field_declaration(ast::as<ast::FieldDeclaration>(node)); break;

  case ast::NodeKind::CapabilityDeclaration: collect_capability_declaration(ast::as<ast::CapabilityDeclaration>(node)); break;

  case ast::NodeKind::GenericParameter: collect_generic_parameter(ast::as<ast::GenericParameter>(node)); break;

  case ast::NodeKind::ImplementationDeclaration: collect_impl_declaration(ast::as<ast::ImplDeclaration>(node)); break;

  case ast::NodeKind::EnumDeclaration: collect_enum_declaration(ast::as<ast::EnumDeclaration>(node)); break;

  case ast::NodeKind::EnumVariant: collect_enum_variant(ast::as<ast::EnumVariant>(node)); break;

  default: break;
  }
}

void SymbolCollector::collect_module(ast::ModuleDeclaration *node) {

  if (!node || !node->name) return;

  const auto module_name = node->name->get_str();

  // Cria ou reutiliza o módulo.
  auto module_id =context.get_env().modules.register_module(module_name);

  if (!module_id.is_valid()) { return; }

  auto &builtin =context.get_env().modules.get(context.get_env().builtin_module);

  auto &module =context.get_env().modules.get(module_id);

  // O módulo ainda não possui scope.
  ScopeId scope = module.scope_id();

  if (!scope.is_valid()) {

    scope =context.get_env().scopes.create_scope(core::ScopeKind::Module, builtin.scope_id());

    if (!scope.is_valid()) { return; }

    module.set_scope(scope);
  }

  context.unit.semantic.set_module(node, module_id);
  // context.unit.semantic.set_scope(node, scope);

  context.stack.push(scope);

  for (auto *declaration : node->declarations) {

    if (!declaration) continue;

    collect_node(declaration);
  }

  context.stack.pop();
}

void SymbolCollector::collect_block_expression(ast::BlockExpression *node) {

  if (!node) return;

  for (auto *item : node->items) {
    if (item) collect_node(item);
  }
}

} // namespace celestia::semantic