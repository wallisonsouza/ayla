#include "celestia/middleend/lowering/Lowering.hpp"

#include <unordered_map>
#include <utility>

namespace celestia::lowering {

ir::TypeId Lowering::lower_type(semantic::TypeId id) {
  if (!id.is_valid()) return ir::TypeId::invalid();

  if (const auto it = context_.types.find(id); it != context_.types.end())
    return it->second;

  const auto &type = context_.compiler.environment().types.get(id);

  if (type.kind == semantic::TypeKind::Generic ||
      type.kind == semantic::TypeKind::GenericDefinition)
    return ir::TypeId::invalid();

  if (type.kind == semantic::TypeKind::GenericInstance &&
      has_unresolved_generic(id))
    return ir::TypeId::invalid();

  switch (type.kind) {
  case semantic::TypeKind::Primitive:
    return lower_primitive_type(id, static_cast<const semantic::PrimitiveType &>(type));

  case semantic::TypeKind::Function:
    return lower_function_type(id, static_cast<const semantic::FunctionType &>(type));

  case semantic::TypeKind::Enum:
    return lower_enum_type(id, static_cast<const semantic::EnumType &>(type));

  case semantic::TypeKind::Struct:
    return lower_struct_type(id, static_cast<const semantic::StructType &>(type));

  case semantic::TypeKind::GenericInstance:
    return lower_generic_instance_type(id, static_cast<const semantic::GenericInstanceType &>(type));

  case semantic::TypeKind::Generic:
  case semantic::TypeKind::GenericDefinition:
    return ir::TypeId::invalid();
  }

  return ir::TypeId::invalid();
}

const semantic::EnumType *Lowering::get_enum_definition(semantic::TypeId id) const {
  if (!id.is_valid()) return nullptr;

  const auto &types = context_.compiler.environment().types;
  const auto &type = types.get(id);

  if (type.kind == semantic::TypeKind::Enum)
    return &static_cast<const semantic::EnumType &>(type);

  if (type.kind != semantic::TypeKind::GenericInstance)
    return nullptr;

  const auto &instance =
      static_cast<const semantic::GenericInstanceType &>(type);
  if (!instance.constructor.is_valid()) return nullptr;

  const auto &constructor_type = types.get(instance.constructor);
  if (constructor_type.kind != semantic::TypeKind::GenericDefinition)
    return nullptr;

  const auto &constructor =
      static_cast<const semantic::GenericDeclarationType &>(constructor_type);
  if (!constructor.definition.is_valid()) return nullptr;

  const auto &definition = types.get(constructor.definition);
  if (definition.kind != semantic::TypeKind::Enum) return nullptr;

  return &static_cast<const semantic::EnumType &>(definition);
}

bool Lowering::has_unresolved_generic(semantic::TypeId id) const {
  if (!id.is_valid()) return true;

  const auto &type = context_.compiler.environment().types.get(id);
  if (type.kind == semantic::TypeKind::Generic ||
      type.kind == semantic::TypeKind::GenericDefinition)
    return true;

  if (type.kind == semantic::TypeKind::GenericInstance) {
    const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
    for (const auto argument : instance.arguments)
      if (has_unresolved_generic(argument)) return true;
  } else if (type.kind == semantic::TypeKind::Function) {
    const auto &function = static_cast<const semantic::FunctionType &>(type);
    for (const auto parameter : function.params)
      if (has_unresolved_generic(parameter)) return true;
    if (has_unresolved_generic(function.return_type)) return true;
  }

  return false;
}

ir::TypeId Lowering::lower_primitive_type(semantic::TypeId id,
                                           const semantic::PrimitiveType &type) {
  using P = semantic::PrimitiveKind;
  using I = ir::TypeKind;

  I kind = I::Void;
  switch (type.primitive) {
  case P::Void: kind = I::Void; break;
  case P::Bool: kind = I::Bool; break;
  case P::Char: kind = I::Char; break;
  case P::Int: kind = I::Int; break;
  case P::UInt: kind = I::UInt; break;
  case P::Int8: kind = I::Int8; break;
  case P::Int16: kind = I::Int16; break;
  case P::Int32: kind = I::Int32; break;
  case P::Int64: kind = I::Int64; break;
  case P::UInt8: kind = I::UInt8; break;
  case P::UInt16: kind = I::UInt16; break;
  case P::UInt32: kind = I::UInt32; break;
  case P::UInt64: kind = I::UInt64; break;
  case P::F32: kind = I::F32; break;
  case P::F64: kind = I::F64; break;
  case P::String: kind = I::String; break;
  }

  const auto result = context_.ir.get_global().create_primitive_type(kind);
  if (result.is_valid()) context_.types.emplace(id, result);
  return result;
}

ir::TypeId Lowering::lower_function_type(semantic::TypeId id,
                                          const semantic::FunctionType &type) {
  std::vector<ir::TypeId> parameters;
  parameters.reserve(type.params.size());

  for (const auto parameter : type.params) {
    const auto lowered = lower_type(parameter);
    if (!lowered.is_valid()) return ir::TypeId::invalid();
    parameters.push_back(lowered);
  }

  const auto return_type = lower_type(type.return_type);
  if (!return_type.is_valid()) return ir::TypeId::invalid();

  const auto result = context_.ir.get_global().create_function_type(
      std::move(parameters), return_type);
  if (result.is_valid()) context_.types.emplace(id, result);
  return result;
}

ir::TypeId Lowering::lower_enum_type(semantic::TypeId id,
                                      const semantic::EnumType &type) {
  const auto &environment = context_.compiler.environment();
  const auto &symbol = environment.symbols.get(type.symbol);
  auto &global = context_.ir.get_global();

  const auto result = global.create_enum_type(
      context_.ir.module_id, global.intern_string(symbol.name));
  if (!result.is_valid()) return ir::TypeId::invalid();

  // Cache before lowering payloads so recursive enum references reuse this type.
  context_.types.emplace(id, result);

  auto &ir_enum = static_cast<ir::EnumType &>(global.get_type(result));
  if (ir_enum.variants.empty()) {
    for (const auto &variant : type.variants) {
      ir::EnumVariant lowered_variant;
      lowered_variant.name = global.intern_string(variant.name);

      for (const auto payload_type : variant.payload) {
        const auto lowered_payload = lower_type(payload_type);
        if (!lowered_payload.is_valid()) return ir::TypeId::invalid();
        lowered_variant.payload.push_back(lowered_payload);
      }

      ir_enum.variants.push_back(std::move(lowered_variant));
    }
  }

  return result;
}

ir::TypeId Lowering::lower_struct_type(semantic::TypeId id,
                                        const semantic::StructType &type) {
  const auto &environment = context_.compiler.environment();
  const auto &symbol = environment.symbols.get(type.symbol);
  auto &global = context_.ir.get_global();

  const auto [struct_id, created] =
      context_.ir.get_or_create_struct(global.intern_string(symbol.name));
  if (!struct_id.is_valid()) return ir::TypeId::invalid();

  const auto result = global.create_struct_type(context_.ir.module_id, struct_id);
  if (!result.is_valid()) return result;

  // Cache before lowering fields to support recursive struct references.
  context_.types.emplace(id, result);

  if (created) {
    for (const auto &member : type.members) {
      const auto lowered = lower_type(member.type);
      if (!lowered.is_valid()) return ir::TypeId::invalid();

      context_.ir.add_struct_field(
          struct_id, global.intern_string(member.name), lowered);
    }
  }

  return result;
}

ir::TypeId Lowering::lower_generic_instance_type(
    semantic::TypeId id, const semantic::GenericInstanceType &type) {
  const auto &environment = context_.compiler.environment();
  const auto &constructor_type = environment.types.get(type.constructor);
  if (constructor_type.kind != semantic::TypeKind::GenericDefinition)
    return ir::TypeId::invalid();

  const auto &constructor =
      static_cast<const semantic::GenericDeclarationType &>(constructor_type);
  auto &global = context_.ir.get_global();

  // Built-in array is a generic constructor without a nominal declaration.
  if (type.constructor == environment.constructors.array_constructor) {
    if (type.arguments.size() != 1) return ir::TypeId::invalid();

    const auto element_type = lower_type(type.arguments.front());
    if (!element_type.is_valid()) return ir::TypeId::invalid();

    const auto result = global.create_array_type(element_type);
    if (result.is_valid()) context_.types.emplace(id, result);
    return result;
  }

  if (!constructor.definition.is_valid()) return ir::TypeId::invalid();

  const auto &definition_type = environment.types.get(constructor.definition);
  if (constructor.parameters.size() != type.arguments.size())
    return ir::TypeId::invalid();

  std::unordered_map<semantic::TypeId, semantic::TypeId> mapping;
  for (std::size_t i = 0; i < constructor.parameters.size(); ++i)
    mapping.emplace(constructor.parameters[i], type.arguments[i]);

  auto substitute = [&](auto &&self, semantic::TypeId source) -> semantic::TypeId {
    if (!source.is_valid()) return semantic::TypeId::invalid();
    if (const auto found = mapping.find(source); found != mapping.end())
      return found->second;

    const auto &source_type = environment.types.get(source);
    if (source_type.kind != semantic::TypeKind::GenericInstance) return source;

    const auto &nested = static_cast<const semantic::GenericInstanceType &>(source_type);
    std::vector<semantic::TypeId> arguments;
    arguments.reserve(nested.arguments.size());
    for (const auto argument : nested.arguments)
      arguments.push_back(self(self, argument));

    return environment.types.get_or_create_generic_instance(
        nested.constructor, std::move(arguments));
  };

  auto concrete_type_name = [&](auto &&self, semantic::TypeId type_id) -> std::string {
    if (!type_id.is_valid()) return "type";
    const auto &argument_type = environment.types.get(type_id);

    if (argument_type.kind == semantic::TypeKind::Primitive) {
      return std::string(semantic::primitive_kind_name(
          static_cast<const semantic::PrimitiveType &>(argument_type).primitive));
    }

    if (argument_type.kind == semantic::TypeKind::Struct) {
      const auto &argument_struct =
          static_cast<const semantic::StructType &>(argument_type);
      return environment.symbols.get(argument_struct.symbol).name;
    }

    if (argument_type.kind == semantic::TypeKind::Enum) {
      const auto &argument_enum =
          static_cast<const semantic::EnumType &>(argument_type);
      return environment.symbols.get(argument_enum.symbol).name;
    }

    if (argument_type.kind == semantic::TypeKind::GenericInstance) {
      const auto &nested =
          static_cast<const semantic::GenericInstanceType &>(argument_type);
      const auto &nested_constructor_type = environment.types.get(nested.constructor);
      if (nested_constructor_type.kind != semantic::TypeKind::GenericDefinition)
        return "type";

      const auto &nested_constructor =
          static_cast<const semantic::GenericDeclarationType &>(nested_constructor_type);
      std::string name = environment.symbols.get(nested_constructor.symbol).name;
      for (const auto argument : nested.arguments)
        name += "_" + self(self, argument);
      return name;
    }

    if (argument_type.kind == semantic::TypeKind::Function) return "function";
    return "type";
  };

  const auto &constructor_symbol = environment.symbols.get(constructor.symbol);
  std::string name = constructor_symbol.name;
  for (const auto argument : type.arguments)
    name += "_" + concrete_type_name(concrete_type_name, argument);

  if (definition_type.kind == semantic::TypeKind::Enum) {
    const auto &enumeration =
        static_cast<const semantic::EnumType &>(definition_type);
    const auto result = global.create_enum_type(
        context_.ir.module_id, global.intern_string(name));
    if (!result.is_valid()) return ir::TypeId::invalid();

    context_.types.emplace(id, result);
    auto &ir_enum = static_cast<ir::EnumType &>(global.get_type(result));

    if (ir_enum.variants.empty()) {
      for (const auto &variant : enumeration.variants) {
        ir::EnumVariant lowered_variant;
        lowered_variant.name = global.intern_string(variant.name);

        for (const auto payload : variant.payload) {
          const auto concrete_payload = substitute(substitute, payload);
          const auto lowered_payload = lower_type(concrete_payload);
          if (!lowered_payload.is_valid()) return ir::TypeId::invalid();
          lowered_variant.payload.push_back(lowered_payload);
        }

        ir_enum.variants.push_back(std::move(lowered_variant));
      }
    }

    return result;
  }

  if (definition_type.kind != semantic::TypeKind::Struct)
    return ir::TypeId::invalid();

  const auto &definition =
      static_cast<const semantic::StructType &>(definition_type);
  const auto [struct_id, created] =
      context_.ir.get_or_create_struct(global.intern_string(name));
  if (!struct_id.is_valid()) return ir::TypeId::invalid();

  const auto result = global.create_struct_type(context_.ir.module_id, struct_id);
  if (!result.is_valid()) return result;

  context_.types.emplace(id, result);

  if (created) {
    for (const auto &member : definition.members) {
      const auto concrete_member_type = substitute(substitute, member.type);
      const auto lowered = lower_type(concrete_member_type);
      if (!lowered.is_valid()) return ir::TypeId::invalid();

      context_.ir.add_struct_field(
          struct_id, global.intern_string(member.name), lowered);
    }
  }

  return result;
}

} // namespace celestia::lowering
