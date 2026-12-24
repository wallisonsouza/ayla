
#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/core/source/Source.hpp"
#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/diagnostic/StyledText.hpp"
#include "celestia/diagnostic/DiagnosticFormatContext.hpp"
#include "celestia/diagnostic/formatter/DiagnosticValueFormatter.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace diagnostic {

class DiagnosticFormatter {
public:
  // --------------------------------------------------
  // Public API: plain text
  // --------------------------------------------------

  static std::string format(std::string_view message, const Diagnostic &diagnostic, const DiagnosticFormatContext &context) {
    return format(message, diagnostic.arguments, context);
  }

  static std::string format(std::string_view message, LabelCode code, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    std::string result(message);

    for (const auto &argument : arguments) { format_label_argument(result, code, argument, context); }

    return result;
  }

  static std::string format(std::string_view message, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    std::string result(message);

    for (const auto &argument : arguments) { format_argument(result, argument, context); }

    return result;
  }

  // --------------------------------------------------
  // Public API: styled label text
  // --------------------------------------------------

  static StyledText format_styled(std::string_view message, LabelCode code, const std::vector<Argument> &arguments, const DiagnosticFormatContext &context) {
    StyledText result;

    append(result, std::string(message), TextRole::Normal);

    for (const auto &argument : arguments) { format_label_argument_styled(result, code, argument, context); }

    return result;
  }

private:
  // --------------------------------------------------
  // Plain arguments
  // --------------------------------------------------

  static void format_argument(std::string &result, const Argument &argument, const DiagnosticFormatContext &context) {
    std::visit([&](const auto &value) { format_argument_impl(result, value, context); }, argument);
  }

  static void format_argument_impl(std::string &result, BinaryOperation operation, const DiagnosticFormatContext &) {
    replace(result, "{operator}", format_binary_operation(operation));
  }

  static void format_argument_impl(std::string &result, const BinaryOperandTypes &types, const DiagnosticFormatContext &context) {
    replace(result, "{lhs}", DiagnosticValueFormatter::format(types.lhs, context));
    replace(result, "{rhs}", DiagnosticValueFormatter::format(types.rhs, context));
  }

  static void format_argument_impl(std::string &result, const std::string &value, const DiagnosticFormatContext &) { replace(result, "{message}", value); }

  template <typename T> static void format_argument_impl(std::string &result, const T &value, const DiagnosticFormatContext &context) {
    replace(result, "{value}", DiagnosticValueFormatter::format(value, context));
  }

  // --------------------------------------------------
  // Plain label arguments
  // --------------------------------------------------

  static void format_label_argument(std::string &result, LabelCode code, const Argument &argument, const DiagnosticFormatContext &context) {
    std::visit([&](const auto &value) { format_label_argument_impl(result, code, value, context); }, argument);
  }

  static void format_label_argument_impl(std::string &result, LabelCode code, BinaryOperation operation, const DiagnosticFormatContext &) {
    if (code == LabelCode::BinaryOperator) replace(result, "{operator}", format_binary_operation(operation));
  }

  static void format_label_argument_impl(std::string &result, LabelCode code, const BinaryOperandTypes &types, const DiagnosticFormatContext &context) {
    if (code == LabelCode::BinaryOperator) {
      replace(result, "{lhs}", DiagnosticValueFormatter::format(types.lhs, context));
      replace(result, "{rhs}", DiagnosticValueFormatter::format(types.rhs, context));
    }
  }

  static void format_label_argument_impl(std::string &result, LabelCode code, celestia::semantic::TypeId id, const DiagnosticFormatContext &context) {
    const std::string type = DiagnosticValueFormatter::format(id, context);

    switch (code) {
    case LabelCode::ExpectedType:
      replace(result, "{expected}", type);
      replace(result, "{type}", type);
      break;

    case LabelCode::FoundType:
      replace(result, "{found}", type);
      replace(result, "{type}", type);
      break;

    case LabelCode::LeftOperand:
      replace(result, "{left}", type);
      replace(result, "{type}", type);
      break;

    case LabelCode::RightOperand:
      replace(result, "{right}", type);
      replace(result, "{type}", type);
      break;

    default: break;
    }
  }

  template <typename T> static void format_label_argument_impl(std::string &result, LabelCode, const T &value, const DiagnosticFormatContext &context) {
    replace(result, "{value}", DiagnosticValueFormatter::format(value, context));
  }

  // --------------------------------------------------
  // Styled label arguments
  // --------------------------------------------------

  static void format_label_argument_styled(StyledText &result, LabelCode code, const Argument &argument, const DiagnosticFormatContext &context) {
    std::visit([&](const auto &value) { format_label_argument_styled_impl(result, code, value, context); }, argument);
  }

  static void format_label_argument_styled_impl(StyledText &result, LabelCode code, BinaryOperation operation, const DiagnosticFormatContext &) {
    if (code == LabelCode::BinaryOperator) replace_styled(result, "{operator}", format_binary_operation(operation), TextRole::Normal);
  }

  static void format_label_argument_styled_impl(StyledText &result, LabelCode code, const BinaryOperandTypes &types, const DiagnosticFormatContext &context) {
    if (code == LabelCode::BinaryOperator) {
      replace_styled(result, "{lhs}", DiagnosticValueFormatter::format(types.lhs, context), TextRole::Type);
      replace_styled(result, "{rhs}", DiagnosticValueFormatter::format(types.rhs, context), TextRole::Type);
    }
  }

  static void format_label_argument_styled_impl(StyledText &result, LabelCode code, celestia::semantic::TypeId id, const DiagnosticFormatContext &context) {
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

    default: break;
    }
  }

  template <typename T> static void format_label_argument_styled_impl(StyledText &result, LabelCode, const T &value, const DiagnosticFormatContext &context) {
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
  // Fallback value formatting
  // --------------------------------------------------

  template <typename T>
  static std::string format_value(const T &value, const DiagnosticFormatContext &context) {
    return DiagnosticValueFormatter::format(value, context);
  }

  // --------------------------------------------------
  // Replace all occurrences: plain text
  // --------------------------------------------------

  static void replace(std::string &text, std::string_view from, std::string_view to) {
    if (from.empty()) { return; }

    std::size_t pos = 0;

    while ((pos = text.find(from, pos)) != std::string::npos) {
      text.replace(pos, from.size(), to);
      pos += to.size();
    }
  }
};

} // namespace diagnostic