#pragma once
#include "celestia/core/ids/Id.hpp"

namespace celestia::module {

struct ModuleIdTag{};
using ModuleId = Id<ModuleIdTag>;
}