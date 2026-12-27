#pragma once

#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/diagnostic/DiagnosticFormatContext.hpp"
#include "celestia/diagnostic/StyledText.hpp"
#include "celestia/diagnostic/formatter/DiagnosticValueFormatter.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace diagnostic {

class DiagnosticFormatter {
public:
  // --------------------------------------------------
  // Public API: styled text
  // --------------------------------------------------

  static StyledText format_styled(std::string_view message, const Diagnostic &diagnostic, const DiagnosticFormatContext &context) {
    return format_styled(message, diagnostic.arguments, context);
  }

  static StyledText format_styled(std::string_view message, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    StyledText result;
    append(result, std::string(message), TextRole::Normal);

    for (const auto &argument : arguments) {
      format_argument(result, argument, context);
    }

    return result;
  }

  static StyledText format_styled(std::string_view message, LabelCode code, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    StyledText result;
    append(result, std::string(message), TextRole::Normal);

    for (const auto &argument : arguments) {
      format_label_argument(result, code, argument, context);
    }

    return result;
  }

  // --------------------------------------------------
  // Public API: plain text
  // --------------------------------------------------

  static std::string format(std::string_view message, const Diagnostic &diagnostic, const DiagnosticFormatContext &context) {
    return to_string(format_styled(message, diagnostic, context));
  }

  static std::string format(std::string_view message, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    return to_string(format_styled(message, arguments, context));
  }

  static std::string format(std::string_view message, LabelCode code, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    return to_string(format_styled(message, code, arguments, context));
  }

private:
  // --------------------------------------------------
  // Argument formatting
  // --------------------------------------------------

  static void format_argument(StyledText &result, const Argument &argument, const DiagnosticFormatContext &context) {
    std::visit([&](const auto &value) { format_argument_impl(result, value, context); }, argument);
  }

  static void format_argument_impl(StyledText &result, BinaryOperation operation, const DiagnosticFormatContext &) {
    replace_styled(result, "{operator}", format_binary_operation(operation), TextRole::Normal);
  }

  static void format_argument_impl(StyledText &result, const Expected &expected, const DiagnosticFormatContext &context) {
    const char *placeholder = expected.position == ExpectedPosition::Before ? "{expected}" : "{found}";
    replace_styled(result, placeholder, DiagnosticValueFormatter::format(expected, context), TextRole::Normal);
  }

  static void format_argument_impl(StyledText &result, Token *token, const DiagnosticFormatContext &context) {
    replace_styled(result, "{found}", DiagnosticValueFormatter::format(token, context), TextRole::Normal);
  }

  static void format_argument_impl(StyledText &result, const BinaryOperandTypes &types, const DiagnosticFormatContext &context) {
    replace_styled(result, "{lhs}", DiagnosticValueFormatter::format(types.lhs, context), TextRole::Type);
    replace_styled(result, "{rhs}", DiagnosticValueFormatter::format(types.rhs, context), TextRole::Type);
  }

  static void format_argument_impl(StyledText &result, const std::string &value, const DiagnosticFormatContext &) {
    replace_styled(result, "{message}", value, TextRole::Normal);
  }

  static void format_argument_impl(StyledText &result, celestia::semantic::TypeId id, const DiagnosticFormatContext &context) {
    replace_styled(result, "{value}", DiagnosticValueFormatter::format(id, context), TextRole::Type);
  }

  static void format_argument_impl(StyledText &result, celestia::semantic::SymbolId id, const DiagnosticFormatContext &context) {
    replace_styled(result, "{value}", DiagnosticValueFormatter::format(id, context), TextRole::Symbol);
  }

  template <typename T>
  static void format_argument_impl(StyledText &result, const T &value, const DiagnosticFormatContext &context) {
    replace_styled(result, "{value}", DiagnosticValueFormatter::format(value, context), TextRole::Normal);
  }

  // --------------------------------------------------
  // Label argument formatting
  // --------------------------------------------------

  static void format_label_argument(StyledText &result, LabelCode code, const Argument &argument, const DiagnosticFormatContext &context) {
    std::visit([&](const auto &value) { format_label_argument_impl(result, code, value, context); }, argument);
  }

  static void format_label_argument_impl(StyledText &result, LabelCode code, BinaryOperation operation, const DiagnosticFormatContext &) {
    if (code == LabelCode::BinaryOperator) {
      replace_styled(result, "{operator}", format_binary_operation(operation), TextRole::Normal);
    }
  }

  static void format_label_argument_impl(StyledText &result, LabelCode code, const BinaryOperandTypes &types, const DiagnosticFormatContext &context) {
    if (code == LabelCode::BinaryOperator) {
      replace_styled(result, "{lhs}", DiagnosticValueFormatter::format(types.lhs, context), TextRole::Type);
      replace_styled(result, "{rhs}", DiagnosticValueFormatter::format(types.rhs, context), TextRole::Type);
    }
  }

  static void format_label_argument_impl(StyledText &result, LabelCode code, celestia::semantic::TypeId id, const DiagnosticFormatContext &context) {
    const std::string type = DiagnosticValueFormatter::format(id, context);

    switch (code) {
    case LabelCode::ExpectedType:
      replace_styled(result, "{expected}", type, TextRole::Type);
      replace_styled(result, "{type}", type, TextRole::Type);
      break;

    case LabelCode::FoundType:
      replace_styled(result, "{found}", type, TextRole::Type);
      replace_styled(result, "{type}", type, TextRole::Type);
      break;

    case LabelCode::LeftOperand:
      replace_styled(result, "{left}", type, TextRole::Type);
      replace_styled(result, "{type}", type, TextRole::Type);
      break;

    case LabelCode::RightOperand:
      replace_styled(result, "{right}", type, TextRole::Type);
      replace_styled(result, "{type}", type, TextRole::Type);
      break;

    default:
      break;
    }
  }

  template <typename T>
  static void format_label_argument_impl(StyledText &result, LabelCode, const T &value, const DiagnosticFormatContext &context) {
    replace_styled(result, "{value}", DiagnosticValueFormatter::format(value, context), TextRole::Normal);
  }

  // --------------------------------------------------
  // Binary operation
  // --------------------------------------------------

  static std::string format_binary_operation(BinaryOperation operation) {
    switch (operation) {
    case BinaryOperation::Add: return "+";
    case BinaryOperation::Subtract: return "-";
    case BinaryOperation::Multiply: return "*";
    case BinaryOperation::Divide: return "/";
    case BinaryOperation::Modulo: return "%";

    case BinaryOperation::And: return "&&";
    case BinaryOperation::Or: return "||";

    case BinaryOperation::Equal: return "==";
    case BinaryOperation::NotEqual: return "!=";

    case BinaryOperation::Less: return "<";
    case BinaryOperation::LessEqual: return "<=";
    case BinaryOperation::Greater: return ">";
    case BinaryOperation::GreaterEqual: return ">=";

    case BinaryOperation::Assign: return "=";
    }

    return "<unknown operator>";
  }

  // --------------------------------------------------
  // Styled text conversion
  // --------------------------------------------------

  static std::string to_string(const StyledText &text) {
    std::string result;

    for (const auto &segment : text) {
      result += segment.text;
    }

    return result;
  }
};

} // namespace diagnostic
