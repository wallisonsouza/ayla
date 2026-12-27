#pragma once

#include "celestia/middleend/hir/HirProgram.hpp"

namespace celestia::monomorphization {

class Monomorphizer {
public:
  // Collects concrete generic function instantiations requested by checked HIR.
  // Materializing specialized declarations is performed by a later pass
  // implementation once HIR cloning and symbol remapping are available.
  void collect(hir::HIR &program) const;
};

} // namespace celestia::monomorphization
