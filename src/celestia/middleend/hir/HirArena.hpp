#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace celestia::hir {

template <typename T, typename IdT> class Arena {
public:
  IdT add(T value) {
    const auto id = IdT{static_cast<uint32_t>(values_.size())};
    values_.push_back(std::move(value));
    return id;
  }

  T &get(IdT id) { return values_.at(id.index()); }
  const T &get(IdT id) const { return values_.at(id.index()); }
  std::size_t size() const noexcept { return values_.size(); }

private:
  std::vector<T> values_;
};

} // namespace celestia::hir
