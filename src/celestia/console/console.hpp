
#pragma once

#include "color.hpp"
#include "styled_stream.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace debug {

class Console {
private:
  using Clock = std::chrono::steady_clock;

  inline static std::unordered_map<std::string, Clock::time_point> timers;
  inline static Color default_color = Color::White;
  inline static size_t group_depth = 0;

  static void write_indent(std::ostream &out) {
    for (size_t i = 0; i < group_depth; ++i) { out << "│ "; }
  }

  template <typename... Args> static void write_to(std::ostream &out, Color color, const Args &...args) {
    write_indent(out);

    StyledStream stream(out);

    stream << color;
    (stream << ... << args);
    stream << Color::reset();

    out.flush();
  }

  static std::string format_duration(std::chrono::nanoseconds duration) {
    const double ns = static_cast<double>(duration.count());

    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2);

    if (ns >= 1'000'000'000.0) {
      stream << ns / 1'000'000'000.0 << "s";
    } else if (ns >= 1'000'000.0) {
      stream << ns / 1'000'000.0 << "ms";
    } else if (ns >= 1'000.0) {
      stream << ns / 1'000.0 << "us";
    } else {
      stream << ns << "ns";
    }

    return stream.str();
  }

public:
  static void set_color(Color color) { default_color = color; }

  static Color get_color() { return default_color; }

  // Groups

  static void group_start(const std::string &name) {
    write_indent(std::cout);

    StyledStream stream(std::cout);
    stream << Color::BrightCyan << "╭─ " << name << Color::reset();

    std::cout << '\n';
    ++group_depth;
  }

  static void group_end() {
    if (group_depth == 0) {
      warn("group_end chamado sem group_start()");
      return;
    }

    --group_depth;

    write_indent(std::cout);

    StyledStream stream(std::cout);
    stream << Color::BrightCyan << "╰─" << Color::reset();

    std::cout << '\n';
  }

  // Write

  template <typename... Args> static void write(const Args &...args) { write_to(std::cout, default_color, args...); }

  template <typename... Args> static void write(Color color, const Args &...args) { write_to(std::cout, color, args...); }

  // Log

  template <typename... Args> static void log(const Args &...args) {
    write(args...);
    std::cout << '\n';
  }

  template <typename... Args> static void log(Color color, const Args &...args) {
    write(color, args...);
    std::cout << '\n';
  }

  // Warning

  template <typename... Args> static void warn(const Args &...args) {
    write_to(std::cerr, Color::Yellow, "[WARN] ", args...);
    std::cerr << '\n';
  }

  // Error

  template <typename... Args> static void error(const Args &...args) {
    write_to(std::cerr, Color::Red, "[ERROR] ", args...);
    std::cerr << '\n';
  }

  // Debug

  template <typename... Args> static void debug(const Args &...args) {
    write_to(std::cout, Color::Cyan, "[DEBUG] ", args...);
    std::cout << '\n';
  }

  // Timers

  static void time(const std::string &label) {
    timers[label] = Clock::now();
    log(Color::BrightBlack, "[TIME START] ", label);
  }

  static void time_end(const std::string &label) {
    auto it = timers.find(label);

    if (it == timers.end()) {
      warn("time_end chamado sem time(): ", label);
      return;
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - it->second);

    timers.erase(it);

    log(Color::BrightCyan, "[TIME END] ", label, " -> ", format_duration(elapsed));
  }
};

} // namespace debug
