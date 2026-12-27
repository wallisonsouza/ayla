#pragma once
#include <cstdint>
namespace celestia::ir {
enum class InstructionKind : uint8_t {
  Constant, Add, Sub, Mul, Div, Mod,
  Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual,
  Negate, Not,
  MakeInterface, InterfaceCall, Return
};
} // namespace celestia::ir