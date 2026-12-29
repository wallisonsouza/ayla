#include "celestia/middleend/lowering/Lowering.hpp"

#include <stdexcept>
#include <type_traits>
#include <unordered_map>

namespace {
bool block_terminated(celestia::ir::IRContext &ir, celestia::ir::BlockId block) {
  if (!block.is_valid()) return true;
  const auto &instructions = ir.get_module().blocks.get(block).instructions;
  if (instructions.empty()) return false;
  const auto kind = ir.get_module().instructions.get(instructions.back()).kind;
  return kind == celestia::ir::InstructionKind::Return ||
         kind == celestia::ir::InstructionKind::Branch ||
         kind == celestia::ir::InstructionKind::ConditionalBranch;
}
}

namespace celestia::lowering {

ir::InstructionId Lowering::emit(ir::InstructionKind kind,
                                 ir::ValueId result,
                                 std::vector<ir::ValueId> operands,
                                 std::variant<std::monostate, bool, char, int64_t, uint64_t, float, double, std::string> data,
                                 ir::FunctionId callee,
                                 ir::ModuleId callee_module) {
  return context_.ir.append_instruction(context_.block, kind, result, std::move(operands), std::move(data), callee, callee_module);
}

ir::TypeId Lowering::lower_type(semantic::TypeId id) {
  if (!id.is_valid()) return ir::TypeId::invalid();
  if (auto it = context_.types.find(id); it != context_.types.end()) return it->second;

  const auto &type = context_.compiler.environment().types.get(id);

  // Generic instances containing unresolved type parameters are templates,
  // not concrete IR structs. Do not materialize them as empty or ID-named
  // structs; they will be lowered after monomorphization substitutes arguments.
  auto has_unresolved_generic = [&](auto &&self, semantic::TypeId candidate) -> bool {
    if (!candidate.is_valid()) return true;
    const auto &candidate_type = context_.compiler.environment().types.get(candidate);
    if (candidate_type.kind == semantic::TypeKind::Generic || candidate_type.kind == semantic::TypeKind::GenericDefinition) return true;
    if (candidate_type.kind == semantic::TypeKind::GenericInstance) {
      const auto &instance = static_cast<const semantic::GenericInstanceType &>(candidate_type);
      for (auto argument : instance.arguments)
        if (self(self, argument)) return true;
    } else if (candidate_type.kind == semantic::TypeKind::Function) {
      const auto &function = static_cast<const semantic::FunctionType &>(candidate_type);
      for (auto parameter : function.params)
        if (self(self, parameter)) return true;
      if (self(self, function.return_type)) return true;
    }
    return false;
  };

  if ((type.kind == semantic::TypeKind::Generic || type.kind == semantic::TypeKind::GenericDefinition) || (type.kind == semantic::TypeKind::GenericInstance && has_unresolved_generic(has_unresolved_generic, id))) return ir::TypeId::invalid();

  ir::TypeId result = ir::TypeId::invalid();
  auto &global = context_.ir.get_global();

  if (type.kind == semantic::TypeKind::Primitive) {
    const auto primitive = static_cast<const semantic::PrimitiveType &>(type).primitive;
    using P = semantic::PrimitiveKind;
    using I = ir::TypeKind;
    I kind = I::Void;
    switch (primitive) {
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
    result = global.create_primitive_type(kind);
  } else if (type.kind == semantic::TypeKind::Function) {
    const auto &function = static_cast<const semantic::FunctionType &>(type);
    std::vector<ir::TypeId> parameters;
    for (auto parameter : function.params) {
      auto lowered = lower_type(parameter);
      if (!lowered.is_valid()) return ir::TypeId::invalid();
      parameters.push_back(lowered);
    }
    auto return_type = lower_type(function.return_type);
    if (!return_type.is_valid()) return ir::TypeId::invalid();
    result = global.create_function_type(std::move(parameters), return_type);
  } else if (type.kind == semantic::TypeKind::Enum) {
    const auto &enumeration = static_cast<const semantic::EnumType &>(type);
    const auto &symbol = context_.compiler.environment().symbols.get(enumeration.symbol);
    const auto name = global.intern_string(symbol.name);
    result = global.create_enum_type(context_.ir.module_id, name);
    if (!result.is_valid()) return ir::TypeId::invalid();

    // Cache the nominal type before lowering payloads so recursive enum
    // references resolve to the same IR TypeId.
    context_.types.emplace(id, result);
    auto &ir_enum = static_cast<ir::EnumType &>(global.get_type(result));
    if (ir_enum.variants.empty()) {
      for (const auto &variant : enumeration.variants) {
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
  } else if (type.kind == semantic::TypeKind::Struct || type.kind == semantic::TypeKind::GenericInstance) {
    std::vector<std::pair<std::string, semantic::TypeId>> members;
    std::string name;

    auto substitute = [&](auto &&self, semantic::TypeId source, const std::unordered_map<semantic::TypeId, semantic::TypeId> &mapping) -> semantic::TypeId {
      if (!source.is_valid()) return semantic::TypeId::invalid();
      if (auto found = mapping.find(source); found != mapping.end()) return found->second;
      const auto &source_type = context_.compiler.environment().types.get(source);
      if (source_type.kind != semantic::TypeKind::GenericInstance) return source;
      const auto &instance = static_cast<const semantic::GenericInstanceType &>(source_type);
      std::vector<semantic::TypeId> args;
      for (auto arg : instance.arguments) args.push_back(self(self, arg, mapping));
      return context_.compiler.environment().types.get_or_create_generic_instance(instance.constructor, std::move(args));
    };

    if (type.kind == semantic::TypeKind::Struct) {
      const auto &structure = static_cast<const semantic::StructType &>(type);
      const auto &symbol = context_.compiler.environment().symbols.get(structure.symbol);
      name = symbol.name;
      for (const auto &member : structure.members) members.emplace_back(member.name, member.type);
    } else {
      const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
      const auto &constructor_type = context_.compiler.environment().types.get(instance.constructor);
      if (constructor_type.kind != semantic::TypeKind::GenericDefinition) return ir::TypeId::invalid();
      const auto &constructor = static_cast<const semantic::GenericDeclarationType &>(constructor_type);
      const auto &environment = context_.compiler.environment();

      // Built-in array is a generic constructor without a nominal definition.
      if (instance.constructor == environment.constructors.array_constructor) {
        if (instance.arguments.size() != 1) return ir::TypeId::invalid();
        const auto element_type = lower_type(instance.arguments.front());
        if (!element_type.is_valid()) return ir::TypeId::invalid();
        result = global.create_array_type(element_type);
        if (result.is_valid()) context_.types.emplace(id, result);
        return result;
      }

      if (!constructor.definition.is_valid()) return ir::TypeId::invalid();
      const auto &definition_type = environment.types.get(constructor.definition);
      const auto &symbol = environment.symbols.get(constructor.symbol);
      name = symbol.name;

      std::unordered_map<semantic::TypeId, semantic::TypeId> mapping;
      if (constructor.parameters.size() != instance.arguments.size()) return ir::TypeId::invalid();
      for (size_t i = 0; i < constructor.parameters.size(); ++i) mapping.emplace(constructor.parameters[i], instance.arguments[i]);

      if (definition_type.kind == semantic::TypeKind::Enum) {
        auto concrete_type_name = [&](auto &&self, semantic::TypeId type_id) -> std::string {
          const auto &argument_type = environment.types.get(type_id);
          if (argument_type.kind == semantic::TypeKind::Primitive) {
            return std::string(semantic::primitive_kind_name(static_cast<const semantic::PrimitiveType &>(argument_type).primitive));
          }
          if (argument_type.kind == semantic::TypeKind::Struct) {
            return environment.symbols.get(static_cast<const semantic::StructType &>(argument_type).symbol).name;
          }
          if (argument_type.kind == semantic::TypeKind::Enum) {
            return environment.symbols.get(static_cast<const semantic::EnumType &>(argument_type).symbol).name;
          }
          if (argument_type.kind == semantic::TypeKind::GenericInstance) {
            const auto &nested = static_cast<const semantic::GenericInstanceType &>(argument_type);
            const auto &nested_wrapper = environment.types.get(nested.constructor);
            if (nested_wrapper.kind != semantic::TypeKind::GenericDefinition) return "type";
            const auto &nested_generic = static_cast<const semantic::GenericDeclarationType &>(nested_wrapper);
            std::string nested_name = environment.symbols.get(nested_generic.symbol).name;
            for (auto argument : nested.arguments) nested_name += "_" + self(self, argument);
            return nested_name;
          }
          return "type";
        };

        for (const auto argument : instance.arguments) name += "_" + concrete_type_name(concrete_type_name, argument);
        const auto enum_id = global.create_enum_type(context_.ir.module_id, global.intern_string(name));
        if (!enum_id.is_valid()) return ir::TypeId::invalid();
        context_.types.emplace(id, enum_id);

        const auto &enumeration = static_cast<const semantic::EnumType &>(definition_type);
        auto &ir_enum = static_cast<ir::EnumType &>(global.get_type(enum_id));
        if (ir_enum.variants.empty()) {
          for (const auto &variant : enumeration.variants) {
            ir::EnumVariant lowered_variant;
            lowered_variant.name = global.intern_string(variant.name);
            for (const auto payload : variant.payload) {
              const auto concrete_payload = substitute(substitute, payload, mapping);
              const auto lowered_payload = lower_type(concrete_payload);
              if (!lowered_payload.is_valid()) return ir::TypeId::invalid();
              lowered_variant.payload.push_back(lowered_payload);
            }
            ir_enum.variants.push_back(std::move(lowered_variant));
          }
        }
        return enum_id;
      }

      if (definition_type.kind != semantic::TypeKind::Struct) return ir::TypeId::invalid();
      const auto &definition = static_cast<const semantic::StructType &>(definition_type);
      for (const auto &member : definition.members) {
        members.emplace_back(member.name, substitute(substitute, member.type, mapping));
      }
      // Build mangled names from the semantic type structure, never from TypeId.
      // TypeIds are allocation-order dependent and make names such as Pair_96_97.
      auto concrete_type_name = [&](auto &&self, semantic::TypeId type_id) -> std::string {
        const auto &argument_type = context_.compiler.environment().types.get(type_id);
        if (argument_type.kind == semantic::TypeKind::Primitive) { return std::string(semantic::primitive_kind_name(static_cast<const semantic::PrimitiveType &>(argument_type).primitive)); }
        if (argument_type.kind == semantic::TypeKind::Struct) {
          const auto &argument_struct = static_cast<const semantic::StructType &>(argument_type);
          return context_.compiler.environment().symbols.get(argument_struct.symbol).name;
        }
        if (argument_type.kind == semantic::TypeKind::GenericInstance) {
          const auto &nested = static_cast<const semantic::GenericInstanceType &>(argument_type);
          const auto &nested_constructor_type = context_.compiler.environment().types.get(nested.constructor);
          if (nested_constructor_type.kind != semantic::TypeKind::GenericDefinition) return "type";
          const auto &nested_constructor = static_cast<const semantic::GenericDeclarationType &>(nested_constructor_type);
          std::string nested_name = context_.compiler.environment().symbols.get(nested_constructor.symbol).name;
          for (auto nested_argument : nested.arguments) nested_name += "_" + self(self, nested_argument);
          return nested_name;
        }
        if (argument_type.kind == semantic::TypeKind::Function) return "function";
        return "type";
      };

      for (auto argument : instance.arguments) name += "_" + concrete_type_name(concrete_type_name, argument);
    }

    auto struct_name = global.intern_string(name);
    const auto [struct_id, created] = context_.ir.get_or_create_struct(struct_name);
    if (!struct_id.is_valid()) return ir::TypeId::invalid();

    result = global.create_struct_type(context_.ir.module_id, struct_id);
    if (!result.is_valid()) return result;

    // Cache before lowering fields to support recursive struct references.
    context_.types.emplace(id, result);

    // A struct can be requested from several compilation units. Its fields
    // belong to the shared IR declaration and must only be emitted once.
    if (created) {
      for (const auto &[member_name, member_type] : members) {
        auto lowered = lower_type(member_type);
        if (!lowered.is_valid()) return ir::TypeId::invalid();
        context_.ir.add_struct_field(struct_id, global.intern_string(member_name), lowered);
      }
    }
  }

  if (result.is_valid()) context_.types.emplace(id, result);
  return result;
}

void Lowering::declare_module_functions(hir::DeclId module_id) {
  const auto *module = std::get_if<hir::ModuleDeclaration>(&context_.hir.declarations.get(module_id));
  if (!module) return;
  for (const auto declaration : module->declarations) {
    if (const auto *function = std::get_if<hir::FunctionDeclaration>(&context_.hir.declarations.get(declaration))) declare_function(*function);
  }
}

void Lowering::lower_module(hir::DeclId module_id) {
  const auto *module = std::get_if<hir::ModuleDeclaration>(&context_.hir.declarations.get(module_id));
  if (!module) return;
  for (auto declaration : module->declarations) lower_declaration(declaration);
  for (auto declaration : module->declarations) {
    if (const auto *function = std::get_if<hir::FunctionDeclaration>(&context_.hir.declarations.get(declaration))) lower_function_body(*function);
  }
}

void Lowering::lower_declaration(hir::DeclId id) {
  if (!id.is_valid() || context_.hir.is_invalid(id)) return;
  const auto &declaration = context_.hir.declarations.get(id);
  if (const auto *function = std::get_if<hir::FunctionDeclaration>(&declaration)) {
    declare_function(*function);
  } else if (const auto *nested = std::get_if<hir::ModuleDeclaration>(&declaration)) {
    (void)nested;
  } else if (const auto *variable = std::get_if<hir::VariableDeclaration>(&declaration)) {
    lower_variable(*variable);
  }
}

void Lowering::declare_function(const hir::FunctionDeclaration &node) {
  // Generic functions are templates. Only their concrete declarations created
  // by monomorphization may become IR functions.
  if (!node.generic_parameters.empty()) return;
  if (!node.symbol.is_valid() || !node.type.is_valid()) return;
  if (context_.compiler.find_ir_function(node.symbol).function.is_valid()) return;
  const auto &semantic_type = context_.compiler.environment().types.get(node.type);
  if (semantic_type.kind != semantic::TypeKind::Function) return;
  const auto &function_type = static_cast<const semantic::FunctionType &>(semantic_type);
  auto return_type = lower_type(function_type.return_type);
  if (!return_type.is_valid()) return;
  auto name = context_.ir.get_global().intern_string(node.name.text);
  auto function_id = context_.ir.create_function(name, return_type);
  if (!function_id.is_valid()) return;
  context_.compiler.register_ir_function(node.symbol, {context_.ir.module_id, function_id});
}

void Lowering::lower_function_body(const hir::FunctionDeclaration &node) {
  const auto reference = context_.compiler.find_ir_function(node.symbol);
  if (!reference.function.is_valid() || reference.module != context_.ir.module_id || !node.body.is_valid()) return;

  context_.function = reference.function;
  context_.block = context_.ir.create_block(context_.function);

  const auto &semantic_type = context_.compiler.environment().types.get(node.type);
  if (semantic_type.kind == semantic::TypeKind::Function) {
    const auto &function_type = static_cast<const semantic::FunctionType &>(semantic_type);
    for (size_t i = 0; i < node.parameters.size(); ++i) {
      const auto *parameter = std::get_if<hir::NamedPattern>(&context_.hir.patterns.get(node.parameters[i]));
      if (!parameter || !parameter->symbol.is_valid()) continue;
      semantic::TypeId parameter_type = parameter->type;
      if (i < function_type.params.size()) parameter_type = function_type.params[i];
      auto type = lower_type(parameter_type);
      if (!type.is_valid()) continue;
      auto parameter_name = context_.ir.get_global().intern_string(parameter->name.text);
      auto value = context_.ir.create_value(type);
      context_.ir.add_function_parameter(context_.function, parameter_name, value);
      context_.values[parameter->symbol] = value;
    }
  }

  lower_expression(node.body);

  // Void functions may legally fall through (for example, after an if
  // without an else). Every basic block must still end with a terminator.
  if (!block_terminated(context_.ir, context_.block)) {
    const auto return_type = context_.ir.get_module().functions.get(context_.function).return_type;
    if (context_.ir.get_global().get_type(return_type).kind == ir::TypeKind::Void) {
      context_.ir.append_instruction(context_.block, ir::InstructionKind::Return);
    }
  }

  context_.function = ir::FunctionId::invalid();
  context_.block = ir::BlockId::invalid();
}

void Lowering::lower_variable(const hir::VariableDeclaration &node) {
  if (!node.initializer.is_valid() || !node.pattern.is_valid()) return;
  auto value = lower_expression(node.initializer);
  if (!value.is_valid()) return;
  if (const auto *pattern = std::get_if<hir::NamedPattern>(&context_.hir.patterns.get(node.pattern))) {
    if (pattern->symbol.is_valid()) context_.values[pattern->symbol] = value;
  }
}

ir::ValueId Lowering::lower_block(const hir::BlockExpression &node) {
  for (const auto &item : node.items) {
    // Do not emit unreachable instructions after a terminator (return/branch).
    if (block_terminated(context_.ir, context_.block)) break;
    std::visit(
        [&](auto id) {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            lower_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            lower_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            (void)lower_expression(id);
        },
        item.value);
  }

  if (node.value.is_valid() && !block_terminated(context_.ir, context_.block))
    return lower_expression(node.value);

  return ir::ValueId::invalid();
}

void Lowering::lower_statement(hir::StmtId id) {
  if (!id.is_valid()) return;
  const auto &statement = context_.hir.statements.get(id);
  if (const auto *ret = std::get_if<hir::ReturnStatement>(&statement)) {
    ir::ValueId value = ret->value.is_valid() ? lower_expression(ret->value) : ir::ValueId::invalid();
    emit(ir::InstructionKind::Return, ir::ValueId::invalid(), value.is_valid() ? std::vector<ir::ValueId>{value} : std::vector<ir::ValueId>{});
  } else if (const auto *expr = std::get_if<hir::ExpressionStatement>(&statement)) {
    (void)lower_expression(expr->expression);
  }
}

} // namespace celestia::lowering
