#pragma once

#include "celestia/core/token/Location.hpp"

namespace core::source {

struct Source;

struct SourceLocation {
  SourceSlice slice = SourceSlice::EMPTY;
  const Source *source = nullptr;
};

} // namespace core::source
