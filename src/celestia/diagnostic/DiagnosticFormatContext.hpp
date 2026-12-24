#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/core/source/Source.hpp"

namespace diagnostic {

struct DiagnosticFormatContext {
  const CompilerEnvironment &env;
  const core::source::Source &source;
};

} // namespace diagnostic