#pragma once

#include <cstdint>

enum class Modifier : uint8_t { None = 0, Mutable = 1u << 0, Static = 1u << 1, Extern = 1u << 2, Export = 1u << 3 };

constexpr Modifier operator|(Modifier lhs, Modifier rhs) { return static_cast<Modifier>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs)); }

constexpr Modifier operator&(Modifier lhs, Modifier rhs) { return static_cast<Modifier>(static_cast<uint8_t>(lhs) & static_cast<uint8_t>(rhs)); }