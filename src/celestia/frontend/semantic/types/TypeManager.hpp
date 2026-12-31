
#pragma once

#include "celestia/core/memory/Arena.hpp"
#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/frontend/semantic/types/type.hpp"

#include <unordered_map>
#include <utility>
#include <vector>

namespace celestia::semantic {

class TypeManager {
  TypeId never_type_id = TypeId::invalid();

public:
  TypeId get_or_create(SymbolId symbol, TypeKind kind) {
    auto it = types_by_symbol.find(symbol);

    if (it != types_by_symbol.end()) return it->second;

    Type *type = nullptr;

    switch (kind) {
    case TypeKind::Struct: type = arena.alloc<StructType>(symbol); break;

    case TypeKind::Enum: type = arena.alloc<EnumType>(symbol); break;
    case TypeKind::Capability: type = arena.alloc<CapabilityType>(symbol); break;

    case TypeKind::Function: type = arena.alloc<FunctionType>(); break;

    default: return TypeId::invalid();
    }

    auto id = insert(type);
    types_by_symbol.emplace(symbol, id);

    return id;
  }

  TypeId get_or_create_definition(SymbolId symbol, TypeKind kind) {
    auto it = definitions_by_symbol.find(symbol);
    if (it != definitions_by_symbol.end()) {
      TypeId id = it->second;
      return get(id).kind == kind ? id : TypeId::invalid();
    }

    Type *type = nullptr;
    switch (kind) {
    case TypeKind::Struct: type = arena.alloc<StructType>(symbol); break;
    case TypeKind::Enum: type = arena.alloc<EnumType>(symbol); break;
    case TypeKind::Capability: type = arena.alloc<CapabilityType>(symbol); break;
    case TypeKind::Function: type = arena.alloc<FunctionType>(); break;
    default: return TypeId::invalid();
    }

    TypeId id = insert(type);
    definitions_by_symbol.emplace(symbol, id);
    return id;
  }

  TypeId get_or_create_enum_definition(SymbolId symbol) {
    return get_or_create_definition(symbol, TypeKind::Enum);
  }

  TypeId get_or_create_never() {
    if (never_type_id.is_valid()) return never_type_id;

    auto *type = arena.alloc<NeverType>();
    never_type_id = insert(type);

    return never_type_id;
  }

  TypeId get_or_create_primitive(SymbolId symbol, PrimitiveKind primitive) {
    auto it = types_by_symbol.find(symbol);

    if (it != types_by_symbol.end()) return it->second;

    auto *type = arena.alloc<PrimitiveType>(primitive);
    auto id = insert(type);

    types_by_symbol.emplace(symbol, id);

    return id;
  }

  TypeId get_or_create_generic_parameter(SymbolId symbol) {
    auto it = types_by_symbol.find(symbol);
    if (it != types_by_symbol.end()) return get(it->second).kind == TypeKind::Generic ? it->second : TypeId::invalid();

    auto *type = arena.alloc<GenericParameterType>(symbol);
    TypeId id = insert(type);
    types_by_symbol.emplace(symbol, id);
    return id;
  }

  // Creates an independent Self type. A capability symbol already owns its
  // CapabilityType, so its receiver placeholder must not share types_by_symbol.
  TypeId create_generic_parameter(SymbolId symbol) {
    if (!symbol.is_valid()) return TypeId::invalid();
    return insert(arena.alloc<GenericParameterType>(symbol));
  }

  TypeId get_or_create_generic(SymbolId symbol, size_t arity) {
    auto it = types_by_symbol.find(symbol);

    if (it != types_by_symbol.end()) return it->second;

    auto *type = arena.alloc<GenericDeclarationType>(symbol, arity);
    auto id = insert(type);

    types_by_symbol.emplace(symbol, id);

    return id;
  }

  TypeId get_or_create_generic_instance(TypeId constructor, const std::vector<TypeId> &arguments) {

    for (size_t i = 0; i < types.size(); ++i) {
      const auto &base = *types[i];

      if (base.kind != TypeKind::GenericInstance) continue;

      const auto &generic = static_cast<const GenericInstanceType &>(base);

      if (generic.constructor != constructor) continue;

      if (generic.arguments != arguments) continue;

      return TypeId(static_cast<TypeId::ValueType>(i));
    }

    auto *type = arena.alloc<GenericInstanceType>(constructor, arguments);

    return insert(type);
  }

  TypeId create_function(std::vector<TypeId> parameters, TypeId return_type) {

    auto *function = arena.alloc<FunctionType>();
    function->params = std::move(parameters);
    function->return_type = return_type;
    function->return_state = ReturnTypeState::Explicit;

    return insert(function);
  }

  Type &get(TypeId id) { return *types[id.index()]; }

  const Type &get(TypeId id) const { return *types[id.index()]; }

private:
  TypeId insert(Type *type) {
    TypeId id(static_cast<TypeId::ValueType>(types.size()));
    types.push_back(type);
    return id;
  }

private:
  core::memory::Arena arena;
  std::vector<Type *> types;
  std::unordered_map<SymbolId, TypeId> types_by_symbol;
  std::unordered_map<SymbolId, TypeId> definitions_by_symbol;
};

} // namespace celestia::semantic
