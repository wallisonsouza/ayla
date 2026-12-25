#pragma once

#include <functional>
#include <type_traits>
#include <utility>
#include <variant>

struct MatchSuccess {};
struct NoMatch {};
struct MatchError {};

template <typename T> class Match {
public:
  using Storage = std::variant<T, NoMatch, MatchError>;

private:
  Storage m_result;

  explicit Match(Storage result) : m_result(std::move(result)) {}

public:
  template <typename F> auto map(F &&fn) const -> Match<std::invoke_result_t<F, const T &>> {
    using U = std::invoke_result_t<F, const T &>;

    if (is_no_match()) return Match<U>::no_match();
    if (is_error()) return Match<U>::fail();

    return Match<U>::ok(std::invoke(std::forward<F>(fn), value()));
  }

  static Match ok(T value) { return Match(Storage{std::in_place_type<T>, std::move(value)}); }

  static Match no_match() { return Match(Storage{std::in_place_type<NoMatch>}); }

  static Match fail() { return Match(Storage{std::in_place_type<MatchError>}); }

  bool is_ok() const { return std::holds_alternative<T>(m_result); }

  bool is_no_match() const { return std::holds_alternative<NoMatch>(m_result); }

  bool is_error() const { return std::holds_alternative<MatchError>(m_result); }

  T &value() { return std::get<T>(m_result); }

  const T &value() const { return std::get<T>(m_result); }
};