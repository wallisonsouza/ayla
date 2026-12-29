#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"

namespace celestia::semantic {

template <typename T>
struct TypeDefinitionKind;

template <>
struct TypeDefinitionKind<EnumType> {
  static constexpr TypeKind value = TypeKind::Enum;
};

template <>
struct TypeDefinitionKind<StructType> {
  static constexpr TypeKind value = TypeKind::Struct;
};

template <typename T>
const T *get_type_definition(const TypeManager &types, TypeId id) {
  if (!id.is_valid()) return nullptr;

  constexpr auto expected_kind = TypeDefinitionKind<T>::value;
  const auto &type = types.get(id);

  if (type.kind == expected_kind)
    return &static_cast<const T &>(type);

  if (type.kind != TypeKind::GenericInstance)
    return nullptr;

  const auto &instance = static_cast<const GenericInstanceType &>(type);
  if (!instance.constructor.is_valid()) return nullptr;

  const auto &constructor_type = types.get(instance.constructor);
  if (constructor_type.kind != TypeKind::GenericDefinition)
    return nullptr;

  const auto &constructor =
      static_cast<const GenericDeclarationType &>(constructor_type);
  if (!constructor.definition.is_valid()) return nullptr;

  const auto &definition = types.get(constructor.definition);
  if (definition.kind != expected_kind) return nullptr;

  return &static_cast<const T &>(definition);
}

} // namespace celestia::semantic
