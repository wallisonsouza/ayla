#include "celestia/middleend/lowering/Lowering.hpp"

#include <stdexcept>
#include <type_traits>

namespace celestia::lowering {

bool Lowering::block_terminated(ir::BlockId block) const {
  if (!block.is_valid()) return true;
  const auto &instructions = context_.ir.get_module().blocks.get(block).instructions;
  if (instructions.empty()) return false;

  const auto kind = context_.ir.get_module().instructions.get(instructions.back()).kind;
  return kind == ir::InstructionKind::Return ||
         kind == ir::InstructionKind::Branch ||
         kind == ir::InstructionKind::ConditionalBranch ||
         kind == ir::InstructionKind::Unreachable;
}


ir::InstructionId Lowering::emit(ir::InstructionKind kind,
                                 ir::ValueId result,
                                 std::vector<ir::ValueId> operands,
                                 std::variant<std::monostate, bool, char, int64_t, uint64_t, float, double, std::string> data,
                                 ir::FunctionId callee,
                                 ir::ModuleId callee_module) {
  return context_.ir.append_instruction(context_.block, kind, result, std::move(operands), std::move(data), callee, callee_module);
}



void Lowering::declare_module_functions(hir::DeclId module_id) {
  const auto *module = std::get_if<hir::ModuleDeclaration>(&context_.hir.declarations.get(module_id));
  if (!module) return;
  for (const auto declaration : module->declarations) {
    const auto &node = context_.hir.declarations.get(declaration);
    if (const auto *function = std::get_if<hir::FunctionDeclaration>(&node)) {
      declare_function(*function);
    } else if (const auto *implementation = std::get_if<hir::ImplementationDeclaration>(&node)) {
      // Generic implementation members are templates. Their concrete clones
      // are appended to the module by the monomorphizer and declared through
      // the ordinary FunctionDeclaration path. Never emit the unspecialized
      // template as an IR function.
      if (!implementation->generic_parameters.empty()) continue;
      for (const auto member : implementation->members)
        if (const auto *function = std::get_if<hir::FunctionDeclaration>(&context_.hir.declarations.get(member)))
          declare_function(*function);
    }
  }
}

void Lowering::lower_module(hir::DeclId module_id) {
  const auto *module = std::get_if<hir::ModuleDeclaration>(&context_.hir.declarations.get(module_id));
  if (!module) return;
  for (auto declaration : module->declarations) lower_declaration(declaration);
  for (const auto declaration : module->declarations) {
    const auto &node = context_.hir.declarations.get(declaration);
    if (const auto *function = std::get_if<hir::FunctionDeclaration>(&node)) {
      lower_function_body(*function);
    } else if (const auto *implementation = std::get_if<hir::ImplementationDeclaration>(&node)) {
      // The generic implementation body is lowered only through its
      // monomorphized declarations, not through the template member.
      if (!implementation->generic_parameters.empty()) continue;
      for (const auto member : implementation->members)
        if (const auto *function = std::get_if<hir::FunctionDeclaration>(&context_.hir.declarations.get(member)))
          lower_function_body(*function);
    }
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
  std::string function_name = node.name.text;
  if (!node.parameters.empty()) {
    if (const auto *receiver = std::get_if<hir::SelfPattern>(&context_.hir.patterns.get(node.parameters.front()))) {
      if (receiver->type.is_valid()) {
        const auto &receiver_type = context_.compiler.environment().types.get(receiver->type);
        if (receiver_type.kind == semantic::TypeKind::Struct) {
          const auto &structure = static_cast<const semantic::StructType &>(receiver_type);
          function_name = context_.compiler.environment().symbols.get(structure.symbol).name + "::" + node.name.text;
        } else if (receiver_type.kind == semantic::TypeKind::GenericInstance) {
          const auto &instance = static_cast<const semantic::GenericInstanceType &>(receiver_type);
          const auto &constructor_type = context_.compiler.environment().types.get(instance.constructor);
          if (constructor_type.kind == semantic::TypeKind::GenericDefinition) {
            const auto &constructor = static_cast<const semantic::GenericDeclarationType &>(constructor_type);
            function_name = context_.compiler.environment().symbols.get(constructor.symbol).name + "::" + node.name.text;
          }
        }
      }
    }
  }
  auto name = context_.ir.get_global().intern_string(std::move(function_name));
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
      const auto &pattern = context_.hir.patterns.get(node.parameters[i]);
      semantic::SymbolId parameter_symbol = semantic::SymbolId::invalid();
      semantic::TypeId parameter_type = semantic::TypeId::invalid();
      std::string parameter_text = "arg" + std::to_string(i);

      if (const auto *parameter = std::get_if<hir::NamedPattern>(&pattern)) {
        parameter_symbol = parameter->symbol;
        parameter_type = parameter->type;
        parameter_text = parameter->name.text;
      } else if (const auto *receiver = std::get_if<hir::SelfPattern>(&pattern)) {
        parameter_symbol = receiver->symbol;
        parameter_type = receiver->type;
        parameter_text = "self";
      }

      // Pattern types are authoritative here. In generic implementations the
      // FunctionType can still be the unspecialized template signature (and
      // its parameter list may be empty), while HIR patterns already carry
      // the resolved receiver and substituted argument types.
      if (!parameter_type.is_valid() && i < function_type.params.size())
        parameter_type = function_type.params[i];

      const auto type = lower_type(parameter_type);
      if (!type.is_valid()) continue;
      const auto parameter_name = context_.ir.get_global().intern_string(parameter_text);
      const auto value = context_.ir.create_value(type);
      context_.ir.add_function_parameter(context_.function, parameter_name, value);
      if (parameter_symbol.is_valid()) context_.values[parameter_symbol] = value;
    }
  }

  lower_expression(node.body);

  // Void functions may legally fall through (for example, after an if
  // without an else). Every basic block must still end with a terminator.
  if (!block_terminated(context_.block)) {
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
  bind_pattern(node.pattern, value);
}

ir::ValueId Lowering::lower_block(const hir::BlockExpression &node) {
  for (const auto &item : node.items) {
    // Do not emit unreachable instructions after a terminator (return/branch).
    if (block_terminated(context_.block)) break;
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

  if (node.value.is_valid() && !block_terminated(context_.block))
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
