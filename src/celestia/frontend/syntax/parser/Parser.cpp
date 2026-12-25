#include "Parser.hpp"
#include "Panic.hpp"
#include "ParserContext.hpp"

#include "celestia/frontend/ast/declaration/ModuleDeclaration.hpp"

#include "celestia/frontend/ast/expression/BlockExpression.hpp"

#include "celestia/frontend/ast/names/Qualified.hpp"

#include <vector>

#include "debug/Trace.hpp"

namespace celestia::syntax {

Parser::Parser(ParseContext &context) : context(context) {}

Parser::~Parser() = default;

void Parser::run() {

  auto &trace_tokens = context.tokens();
  debug::Trace::header(debug::Category::Parser, "[Parser] begin token={}", static_cast<uint32_t>(trace_tokens.kind()));

  auto *root = context.get_ast().alloc<ast::RootNode>();

  auto &tokens = context.tokens();

  // Primeiro conteúdo do arquivo
  while (!tokens.is_end() && tokens.kind() == TokenKind::NEW_LINE) { tokens.consume(); }

  // Primeiro módulo
  if (tokens.kind() == TokenKind::MODULE_KEYWORD) {

    // O arquivo começa com um módulo explícito.
    auto *module = parse_explicit_module();

    if (!module) return;

    root->modules.push_back(module);

  } else {

    // O arquivo começa com declarações/expressões.
    // Portanto, elas pertencem ao módulo implícito.
    auto *module = create_implicit_module();

    if (!module) return;

    root->modules.push_back(module);

    parse_module_body(module);
  }

  // Módulos explícitos seguintes
  while (!tokens.is_end()) {

    // Ignora linhas vazias entre módulos.
    while (!tokens.is_end() && tokens.kind() == TokenKind::NEW_LINE) { tokens.consume(); }

    if (tokens.is_end()) break;

    if (tokens.kind() != TokenKind::MODULE_KEYWORD) {
      tokens.consume();
      continue;
    }

    auto *module = parse_explicit_module();

    if (!module) return;

    root->modules.push_back(module);
  }

  context.unit.root = root;
}

// Implicit module
ast::ModuleDeclaration *Parser::create_implicit_module() {

  auto relative = std::filesystem::relative(context.unit.source.path, context.env.root);

  std::vector<ast::Identifier *> parts;

  for (const auto &part : relative) {

    std::string name;

    if (part.extension() == ".ayla")
      name = part.stem().string();
    else
      name = part.string();

    if (name.empty() || name == ".") continue;

    parts.push_back(context.get_ast().alloc<ast::Identifier>(name));
  }

  auto *name = context.get_ast().alloc<ast::QualifiedName>(std::move(parts));

  return context.get_ast().alloc<ast::ModuleDeclaration>(name);
}

// Explicit module
ast::ModuleDeclaration *Parser::parse_explicit_module() {

  auto result = parse_module_declaration();

  if (result.is_error()) return nullptr;

  if (result.is_no_match()) return nullptr;

  auto *module = result.value();

  if (!module) return nullptr;

  parse_module_body(module);

  return module;
}

// Module body
void Parser::parse_module_body(ast::ModuleDeclaration *module) {

  assert(module);
  debug::Trace::header(debug::Category::Parser, "[ModuleBody] begin token={}", static_cast<uint32_t>(context.tokens().kind()));

  auto &tokens = context.tokens();

  ast::BlockExpression *init = nullptr;

  while (!tokens.is_end()) {

    // Um novo module inicia outro módulo.
    if (tokens.kind() == TokenKind::MODULE_KEYWORD) { break; }

    debug::Trace::log(debug::Category::Parser, "[ModuleBody] item token={}", static_cast<uint32_t>(tokens.kind()));
    auto declaration = parse_declaration();
    debug::Trace::log(debug::Category::Parser, "[ModuleBody] declaration status={} next={}", declaration.is_ok() ? "ok" : (declaration.is_error() ? "error" : "no-match"),
                      static_cast<uint32_t>(tokens.kind()));

    if (declaration.is_error()) {
      debug::Trace::log(debug::Category::Parser, "[ModuleBody] declaration failed; recovering token={}", static_cast<uint32_t>(tokens.kind()));

      const auto failed_position = tokens.position();
      Panic::synchronize_declaration(context);

      if (tokens.check(TokenKind::MODULE_KEYWORD)) break;

      // A failed declaration may leave its closing brace at the cursor.
      // It belongs to the malformed declaration, not to the next module item.
      if (tokens.check(TokenKind::CLOSE_BRACE)) {
        tokens.consume();
        continue;
      }

      // Keep the parser progressing even if a declaration parser failed
      // without consuming a token or finding a synchronization point.
      if (tokens.position() == failed_position && !tokens.is_end()) tokens.consume();

      continue;
    }

    if (declaration.is_ok()) {
      module->declarations.push_back(declaration.value());
      continue;
    }

    const auto expression_start = tokens.position();
    auto expression = parse_expression();

    if (expression.is_ok()) {
      if (!init) init = context.get_ast().alloc<ast::BlockExpression>(std::vector<ast::BlockItem *>{}, nullptr);

      init->items.push_back(expression.value());
      continue;
    }

    if (expression.is_error()) {
      Panic::synchronize_declaration(context);
      if (tokens.position() == expression_start && !tokens.is_end()) tokens.consume();
      continue;
    }

    // The token sequence was neither a declaration nor a valid expression.
    // Synchronize at the next declaration instead of consuming one arbitrary
    // token and potentially losing the beginning of the next declaration.
    const auto failed_position = tokens.position();
    Panic::synchronize_declaration(context);

    if (tokens.check(TokenKind::MODULE_KEYWORD)) break;

    if (tokens.check(TokenKind::CLOSE_BRACE)) {
      tokens.consume();
      continue;
    }

    if (tokens.position() == failed_position && !tokens.is_end()) tokens.consume();
  }

  if (init) {

    auto *module_init = context.get_ast().alloc<ast::ModuleInitDeclaration>(init);

    module->declarations.push_back(module_init);
  }
}

} // namespace celestia::syntax