#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/core/source/Source.hpp"

#include "celestia/diagnostic/Diagnostic.hpp"
#include "celestia/diagnostic/DiagnosticMessages.hpp"
#include "celestia/diagnostic/Formatter.hpp"
#include "celestia/diagnostic/StyledText.hpp"
#include "celestia/diagnostic/Theme.hpp"
#include "celestia/diagnostic/text/LineCutter.hpp"
#include "celestia/diagnostic/text/MarkerBuilder.hpp"

#include "celestia/console/color.hpp"
#include "celestia/console/console.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace diagnostic {

// -----------------------------------------------------------------------------
// Marker configuration
// -----------------------------------------------------------------------------

inline char marker_symbol(LabelCode code) {
  switch (code) {
  case LabelCode::ExpectedType: return '~';

  case LabelCode::BinaryOperator: return '^';
  case LabelCode::LeftOperand:
  case LabelCode::RightOperand: return '-';

  case LabelCode::FoundType: return '^';

  default: return '^';
  }
}

// -----------------------------------------------------------------------------
// Prepared label data
// -----------------------------------------------------------------------------

struct PreparedAnnotation {
  std::size_t column;
  StyledText text;
};

struct PreparedLabels {
  std::string markers;
  std::vector<PreparedAnnotation> annotations;
};

// -----------------------------------------------------------------------------
// Diagnostic header
// -----------------------------------------------------------------------------

inline void print_header(const Diagnostic &diagnostic, const core::source::Source &source, const CompilerEnvironment &env) {

  const auto message = get_message(diagnostic.code);
  const auto severity = diagnostic.severity == Severity::Warning ? "warning" : "error";

  debug::Console::write(debug::Color::MediumSlateBlue, severity,"[", message.origin, "]",  ": ", debug::Color::SoftRed, message.title);

  // Binary-operation diagnostics already show their detailed explanation at the operator.
  if (diagnostic.code != DiagnosticCode::InvalidBinaryOperation) {
    const auto details = DiagnosticFormatter::format(message.text, diagnostic, DiagnosticFormatContext{.env = env, .source = source});

    if (!details.empty() && details != message.title) {
      debug::Console::write(debug::Color::SoftRed, ": ", details);
    }
  }

  debug::Console::log(debug::Color::White, "");
}

inline void print_file_info(SourceSlice slice, const core::source::Source &source) {

  const auto absolute = std::filesystem::absolute(source.path);

  debug::Console::log(debug::Color::White, " --> ", debug::Color::BrightBlack, "\"", absolute.string(), "\"", theme::Separator, ":", slice.begin.line, ":", slice.begin.column);
}

// -----------------------------------------------------------------------------
// Label preparation
// -----------------------------------------------------------------------------

inline PreparedLabels prepare_labels(const std::vector<Label> &labels, const LineCut &cut, MarkerBuilder &marker, const CompilerEnvironment &env, const core::source::Source &source) {

  PreparedLabels prepared;

  prepared.annotations.reserve(labels.size());

  for (const auto &label : labels) {
    const auto symbol = marker_symbol(label.code);
    const std::string mark(1, symbol);

    std::string underline;
    if (label.code == LabelCode::BinaryOperator) {
      const auto span = label.location.slice.get_span();
      const auto center = span.begin + (span.end - span.begin) / 2;
      underline = marker.caret(cut, core::source::Span{center, center + 1});
    } else {
      underline = marker.underline(cut, label.location.slice.get_span(), " ", mark);
    }

    const auto column = underline.find_first_not_of(' ');

    // Ignora spans que não aparecem no trecho renderizado.
    if (column == std::string::npos) { continue; }

    // Combina os marcadores em uma única linha.
    if (prepared.markers.size() < underline.size()) { prepared.markers.resize(underline.size(), ' '); }

    for (std::size_t i = 0; i < underline.size(); ++i) {
      if (underline[i] != ' ') { prepared.markers[i] = underline[i]; }
    }

    const auto message_it = label_messages.find(label.code);

    if (message_it == label_messages.end()) { continue; }

    prepared.annotations.push_back({
        .column = column,
        .text = DiagnosticFormatter::format_styled(message_it->second.text, label.code, label.arguments, DiagnosticFormatContext{.env = env, .source = source}),
    });
  }

  // Ordena pela posição visual, da esquerda para a direita.
  std::stable_sort(prepared.annotations.begin(), prepared.annotations.end(), [](const PreparedAnnotation &a, const PreparedAnnotation &b) { return a.column < b.column; });

  return prepared;
}

// -----------------------------------------------------------------------------
// Source line
// -----------------------------------------------------------------------------

inline void print_source_line(const LineCut &cut, std::size_t line_number) { debug::Console::log(debug::Color::BrightBlack, line_number, theme::Separator, " | ", theme::Source, cut.text); }

// -----------------------------------------------------------------------------
// Combined markers
// -----------------------------------------------------------------------------

inline void print_labels(const PreparedLabels &labels) {
  if (labels.markers.empty()) { return; }

  debug::Console::log(debug::Color::BrightBlack, " ", theme::Separator, " | ", debug::Color::SoftYellow, labels.markers);
}

// -----------------------------------------------------------------------------
// Annotation colors
// -----------------------------------------------------------------------------

inline debug::Color annotation_color(TextRole role) {
  switch (role) {
  case TextRole::Type: return debug::Color::SoftYellow;
  case TextRole::Symbol: return debug::Color::SoftCyan;
  case TextRole::String: return debug::Color::SoftGreen;
  case TextRole::Number: return debug::Color::SoftMagenta;
  default: return debug::Color::White;
  }
}

// -----------------------------------------------------------------------------
// Hierarchical annotations
// -----------------------------------------------------------------------------

inline void print_labels_hierarchy(const std::vector<PreparedAnnotation> &annotations) {

  for (std::size_t i = annotations.size(); i-- > 0;) {
    const auto &annotation = annotations[i];

    std::string connectors(annotation.column + 1, ' ');

    for (std::size_t j = 0; j <= i; ++j) { connectors[annotations[j].column] = '|'; }

    // Imprime os conectores sem encerrar a linha.
    debug::Console::write(theme::Separator, " ", " | ", debug::Color::SoftYellow, connectors, " ");

    // Imprime cada segmento com sua cor semântica.
    for (const auto &segment : annotation.text) { debug::Console::write(annotation_color(segment.role), segment.text); }

    // Encerra a linha.
    debug::Console::log(debug::Color::White, "");
  }
}

// -----------------------------------------------------------------------------
// Diagnostic entry point
// -----------------------------------------------------------------------------

inline void print_diagnostic(const Diagnostic &diagnostic, const core::source::Source &fallback_source, const CompilerEnvironment &env) {
  const auto &primary_source = diagnostic.primary.source ? *diagnostic.primary.source : fallback_source;
  const auto &primary_slice = diagnostic.primary.slice;

  print_header(diagnostic, primary_source, env);

  std::vector<Label> primary_labels;
  std::vector<Label> previous_declarations;
  struct LabelGroup {
    const core::source::Source *source;
    SourceSlice slice;
    std::vector<Label> labels;
  };
  std::vector<LabelGroup> secondary_groups;

  for (const auto &label : diagnostic.labels) {
    if (label.code == LabelCode::PreviousDeclaration) {
      previous_declarations.push_back(label);
      continue;
    }

    const auto *label_source = label.location.source ? label.location.source : &primary_source;
    if (label_source == &primary_source && label.location.slice.begin.line == primary_slice.begin.line) {
      primary_labels.push_back(label);
      continue;
    }

    auto group = std::find_if(secondary_groups.begin(), secondary_groups.end(), [&](const LabelGroup &candidate) {
      return candidate.source == label_source && candidate.slice.begin.line == label.location.slice.begin.line;
    });
    if (group == secondary_groups.end()) {
      secondary_groups.push_back({label_source, label.location.slice, {label}});
    } else {
      group->labels.push_back(label);
    }
  }

  LineCutter cutter;
  print_file_info(primary_slice, primary_source);

  MarkerBuilder primary_marker(primary_source.buffer);
  const auto primary_cut = cutter.cut(primary_source, primary_slice);
  const auto labels = prepare_labels(primary_labels, primary_cut, primary_marker, env, primary_source);

  print_source_line(primary_cut, primary_slice.begin.line);
  print_labels(labels);
  print_labels_hierarchy(labels.annotations);

  // Labels on other source lines need their own source excerpt and marker.
  for (const auto &group : secondary_groups) {
    print_file_info(group.slice, *group.source);

    MarkerBuilder secondary_marker(group.source->buffer);
    const auto secondary_cut = cutter.cut(*group.source, group.slice);
    const auto secondary_labels = prepare_labels(group.labels, secondary_cut, secondary_marker, env, *group.source);

    print_source_line(secondary_cut, group.slice.begin.line);
    print_labels(secondary_labels);
    print_labels_hierarchy(secondary_labels.annotations);
  }

  for (const auto &previous : previous_declarations) {
    const auto &previous_source = previous.location.source ? *previous.location.source : primary_source;

    print_file_info(previous.location.slice, previous_source);

    MarkerBuilder previous_marker(previous_source.buffer);
    const auto previous_cut = cutter.cut(previous_source, previous.location.slice);
    const std::vector<Label> previous_label{previous};
    const auto previous_labels = prepare_labels(previous_label, previous_cut, previous_marker, env, previous_source);

    print_source_line(previous_cut, previous.location.slice.begin.line);
    print_labels(previous_labels);
    print_labels_hierarchy(previous_labels.annotations);
  }
}

} // namespace diagnostic