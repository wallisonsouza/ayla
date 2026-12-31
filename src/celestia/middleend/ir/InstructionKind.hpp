#pragma once
#include <cstdint>
namespace celestia::ir {
enum class InstructionKind : uint8_t {
  Constant, Add, Sub, Mul, Div, Mod, And, Or,
  Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual,
  Negate, Not, MakeInterface, InterfaceCall, Call, Return,
  MakeStruct, MakeEnum, GetEnumTag, ExtractEnumPayload, ExtractField, StoreField, Branch, ConditionalBranch, Unreachable, Phi
};
} // namespace celestia::ir
