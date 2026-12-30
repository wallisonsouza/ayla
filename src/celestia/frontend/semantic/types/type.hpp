#pragma once

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "celestia/frontend/semantic/id/ids.hpp"
#include "celestia/frontend/semantic/types/PrimitiveType.hpp"
#include "celestia/frontend/semantic/types/TypeKind.hpp"

namespace celestia::semantic {

enum class ReturnTypeState { Explicit, Inferred, Pending };

struct Type {
  TypeKind kind;

  ReturnTypeState return_state = ReturnTypeState::Pending;

  explicit Type(TypeKind kind) : kind(kind) {}

  virtual ~Type() = default;

  virtual std::string to_string() const {
    switch (kind) {
    case TypeKind::Unknown: return "Unknown";

    case TypeKind::Never: return "Never";

    case TypeKind::Primitive: return "Primitive";

    case TypeKind::Function: return "Function";

    case TypeKind::Reference: return "Reference";

    case TypeKind::Object: return "Object";

    case TypeKind::Struct: return "Struct";
    case TypeKind::Enum: return "Enum";

    case TypeKind::GenericInstance: return "GenericInstance";

    case TypeKind::GenericDefinition: return "GenericDefinition";

    case TypeKind::Generic: return "GenericParameter";
    }

    return "Invalid";
  }
};

struct NeverType : Type {
  NeverType() : Type(TypeKind::Never) {}
};

struct PrimitiveType : Type {
  PrimitiveKind primitive;

  explicit PrimitiveType(PrimitiveKind primitive) : Type(TypeKind::Primitive), primitive(primitive) {}

  std::string to_string() const override { return std::string(primitive_kind_name(primitive)); }
};

struct ObjectType : Type {
  std::unordered_map<std::string, TypeId> members;

  ObjectType() : Type(TypeKind::Object) {}

  bool has_member(const std::string &name) const { return members.find(name) != members.end(); }

  TypeId get_member(const std::string &name) const {
    auto it = members.find(name);

    if (it == members.end()) return TypeId::invalid();

    return it->second;
  }

  void add_member(const std::string &name, TypeId type) { members[name] = type; }
};

struct ModuleType : ObjectType {};

struct GenericParameterType : Type {
  SymbolId symbol;

  explicit GenericParameterType(SymbolId symbol) : Type(TypeKind::Generic), symbol(symbol) {}
};

struct GenericDeclarationType : Type {
  SymbolId symbol;
  TypeId definition = TypeId::invalid();
  std::vector<TypeId> parameters;

  size_t arity;

  GenericDeclarationType(SymbolId symbol, size_t arity) : Type(TypeKind::GenericDefinition), symbol(symbol), arity(arity) {}
};

struct GenericInstanceType : Type {
  TypeId constructor;
  std::vector<TypeId> arguments;

  GenericInstanceType(TypeId constructor, std::vector<TypeId> arguments) : Type(TypeKind::GenericInstance), constructor(constructor), arguments(std::move(arguments)) {}
};

struct StructMember {
  std::string name;
  TypeId type;
};


struct EnumVariant {
  std::string name;
  SymbolId symbol;
  std::vector<TypeId> payload;
};

struct ReferenceType : Type {
  TypeId target = TypeId::invalid();
  bool is_mutable = false;

  ReferenceType(TypeId target, bool is_mutable)
      : Type(TypeKind::Reference), target(target), is_mutable(is_mutable) {}

  std::string to_string() const override {
    return std::string(is_mutable ? "&mut " : "&") + "type";
  }
};

struct FunctionType : Type {
  std::vector<TypeId> params;
  TypeId return_type = TypeId::invalid();

  FunctionType() : Type(TypeKind::Function) {}
};

struct StructType : Type {

  SymbolId symbol;

  std::vector<StructMember> members;

  std::unordered_map<std::string, size_t> member_lookup;

  explicit StructType(SymbolId symbol) : Type(TypeKind::Struct), symbol(symbol) {}

  bool has_member(const std::string &name) const { return member_lookup.find(name) != member_lookup.end(); }

  TypeId get_member(const std::string &name) const {

    auto it = member_lookup.find(name);

    if (it == member_lookup.end()) return TypeId::invalid();

    return members[it->second].type;
  }

  void add_member(std::string name, TypeId type) {

    const size_t index = members.size();

    members.push_back({std::move(name), type});

    member_lookup.emplace(members[index].name, index);
  }
};

struct EnumType : Type {
  SymbolId symbol;

  std::vector<EnumVariant> variants;
  std::unordered_map<std::string, size_t> variant_lookup;

  explicit EnumType(SymbolId symbol) : Type(TypeKind::Enum), symbol(symbol) {}

  bool has_variant(const std::string &name) const { return variant_lookup.find(name) != variant_lookup.end(); }

  const EnumVariant *get_variant(const std::string &name) const {
    auto it = variant_lookup.find(name);

    if (it == variant_lookup.end()) return nullptr;

    return &variants[it->second];
  }

  void add_variant(EnumVariant variant) {
    const size_t index = variants.size();

    variant_lookup.emplace(variant.name, index);
    variants.push_back(std::move(variant));
  }
};

} // namespace celestia::semantic