#include "celestia/diagnostic/formatter/DiagnosticValueFormatter.hpp"
#include "celestia/frontend/semantic/symbol/SymbolKind.hpp"

#include <type_traits>

namespace diagnostic {

// --------------------------------------------------
// Token
// --------------------------------------------------

std::string DiagnosticValueFormatter::format(Token *token, const DiagnosticFormatContext &context) {

  if (!token) return "unknown token";

  switch (token->kind()) {
  case TokenKind::NEW_LINE: return "end of statement";

  case TokenKind::EndOfFile: return "end of file";

  default: break;
  }

  const auto span = token->slice.get_span();
  const auto lexeme = context.source.buffer.get_view(span);

  return "'" + std::string(lexeme) + "'";
}

// --------------------------------------------------
// TokenKind
// --------------------------------------------------

std::string DiagnosticValueFormatter::format(TokenKind kind, const DiagnosticFormatContext &context) {

  auto *desc = context.env.language.tokens.lookup_by_kind(kind);

  if (!desc) return "unknown token";

  return "'" + std::string(desc->name) + "'";
}

// --------------------------------------------------
// Expected
// --------------------------------------------------

std::string DiagnosticValueFormatter::format(const Expected &expected, const DiagnosticFormatContext &context) {

  return std::visit(
      [&](const auto &value) -> std::string {
        using T = std::decay_t<decltype(value)>;

        if constexpr (std::is_same_v<T, TokenKind>) {
          return format(value, context);
        } else {
          switch (value) {
          case ExpectedKind::Identifier: return "an identifier";

          case ExpectedKind::Expression: return "an expression";

          case ExpectedKind::Statement: return "a statement";

          case ExpectedKind::Pattern: return "a pattern";

          case ExpectedKind::Type: return "a type";

          case ExpectedKind::Declaration: return "a declaration";
          }

          std::unreachable();
        }
      },
      expected.value);
}

// --------------------------------------------------
// TypeId
// --------------------------------------------------

std::string DiagnosticValueFormatter::format(celestia::semantic::TypeId id, const DiagnosticFormatContext &context) {

  if (!id.is_valid()) return "<invalid type>";

  const auto &env = context.env;
  const auto &type = env.types.get(id);

  switch (type.kind) {
  case celestia::semantic::TypeKind::Primitive: {
    const auto &primitive = static_cast<const celestia::semantic::PrimitiveType &>(type);

    return std::string(primitive_kind_name(primitive.primitive));
  }

  case celestia::semantic::TypeKind::Generic: {
    const auto &generic = static_cast<const celestia::semantic::GenericDeclarationType &>(type);

    const auto &symbol = env.symbols.get(generic.symbol);

    std::string result = symbol.name;

    if (generic.arity > 0) {
      result += "<";

      for (std::size_t i = 0; i < generic.arity; ++i) {
        if (i > 0) result += ", ";

        result += "?";
      }

      result += ">";
    }

    return result;
  }

  case celestia::semantic::TypeKind::Enum: {
    const auto &enum_type = static_cast<const celestia::semantic::EnumType &>(type);

    return env.symbols.get(enum_type.symbol).name;
  }

  case celestia::semantic::TypeKind::Struct: {
    const auto &structure = static_cast<const celestia::semantic::StructType &>(type);

    return env.symbols.get(structure.symbol).name;
  }

  case celestia::semantic::TypeKind::Reference: {
    const auto &reference = static_cast<const celestia::semantic::ReferenceType &>(type);
    return std::string(reference.is_mutable ? "&mut " : "&") + format(reference.target, context);
  }

  case celestia::semantic::TypeKind::GenericInstance: {
    const auto &generic = static_cast<const celestia::semantic::GenericInstanceType &>(type);

    const auto &constructor = env.types.get(generic.constructor);

    const auto &declaration = static_cast<const celestia::semantic::GenericDeclarationType &>(constructor);

    const auto &symbol = env.symbols.get(declaration.symbol);

    std::string result = symbol.name;

    if (!generic.arguments.empty()) {
      result += "<";

      for (std::size_t i = 0; i < generic.arguments.size(); ++i) {
        if (i > 0) result += ", ";

        result += format(generic.arguments[i], context);
      }

      result += ">";
    }

    return result;
  }

  default: return type.to_string();
  }
}

// --------------------------------------------------
// SymbolId
// --------------------------------------------------

std::string DiagnosticValueFormatter::format(celestia::semantic::SymbolId id, const DiagnosticFormatContext &context) {

  if (!id.is_valid()) return "<invalid symbol>";

  const auto &symbol = context.env.symbols.get(id);

  return std::string(symbol_kind_name(symbol.kind)) + " '" + symbol.name + "'";
}

} // namespace diagnostic