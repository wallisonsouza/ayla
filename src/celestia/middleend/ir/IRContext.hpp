#pragma once

#include <utility>
#include <vector>
#include "celestia/middleend/ir/IRGlobal.hpp"
#include "celestia/middleend/ir/IRProgram.hpp"
#include "celestia/middleend/ir/Value.hpp"

namespace celestia::ir {
class IRContext {
private:
  IRProgram &program;
public:
  ModuleId module_id;
  IRContext(IRProgram &program, ModuleId module_id) : program(program), module_id(module_id) {}
  IRProgram &get_program() { return program; }
  IRGlobalContext &get_global() { return program.get_global(); }
  IRModule &get_module() { return program.get_module(module_id); }

  void add_module_import(ModuleId imported_module) {
    if (imported_module.is_valid()) get_module().imports.push_back(imported_module);
  }

  FunctionId create_function(StringId name, TypeId return_type) {
    if (!name.is_valid() || !return_type.is_valid()) return FunctionId::invalid();
    return get_module().functions.create([&](FunctionId id) {
      return Function{.id=id,.name=name,.return_type=return_type,.entry=BlockId::invalid(),.parameters={},.blocks={}};
    });
  }

  BlockId create_block(FunctionId function_id) {
    if (!function_id.is_valid()) return BlockId::invalid();
    auto block_id=get_module().blocks.create([](BlockId id){ return Block{.id=id,.instructions={}}; });
    auto &function=get_module().functions.get(function_id);
    if (!function.entry.is_valid()) function.entry=block_id;
    function.blocks.push_back(block_id);
    return block_id;
  }

  InstructionId append_instruction(BlockId block_id, InstructionKind kind, ValueId result=ValueId::invalid(),
                                    std::vector<ValueId> operands={}, std::variant<std::monostate,bool,char,int64_t,uint64_t,float,double,std::string> data={},
                                    FunctionId callee=FunctionId::invalid(),
                                    ModuleId callee_module=ModuleId::invalid(),
                                    BlockId true_target=BlockId::invalid(),
                                    BlockId false_target=BlockId::invalid()) {
    if (!block_id.is_valid()) return InstructionId::invalid();
    auto id=get_module().instructions.create([&](InstructionId instruction_id) {
      return Instruction{.id=instruction_id,.kind=kind,.callee_module=callee_module,.callee=callee,.result=result,.operands=std::move(operands),.true_target=true_target,.false_target=false_target,.data=std::move(data)};
    });
    get_module().blocks.get(block_id).instructions.push_back(id);
    return id;
  }

  void add_function_parameter(FunctionId function_id,StringId name,ValueId value) {
    if (!function_id.is_valid()||!name.is_valid()||!value.is_valid()) return;
    auto &function=get_module().functions.get(function_id);
    function.parameters.push_back({.name=name,.value=value,.type=get_value(value).type});
  }

  StructId create_struct(StringId name) {
    if(!name.is_valid()) return StructId::invalid();
    return get_module().structs.create([&](StructId id){return Struct{.id=id,.name=name,.fields={}};});
  }

  // Struct types are lowered by multiple compilation units into the same IR
  // module. Reuse an existing declaration instead of creating duplicate
  // StructIds for the same module-local name.
  std::pair<StructId, bool> get_or_create_struct(StringId name) {
    if (!name.is_valid()) return {StructId::invalid(), false};

    auto &module = get_module();
    for (std::size_t i = 0; i < module.structs.size(); ++i) {
      StructId id{static_cast<uint32_t>(i)};
      if (module.structs.get(id).name == name) return {id, false};
    }

    auto id = create_struct(name);
    return {id, id.is_valid()};
  }
  void add_struct_field(StructId id,StringId name,TypeId type) {
    if(!id.is_valid()||!name.is_valid()||!type.is_valid()) return;
    get_module().structs.get(id).fields.push_back({.name=name,.type=type});
  }
  InterfaceId create_interface(StringId name) {
    if(!name.is_valid()) return InterfaceId::invalid();
    return get_module().interfaces.create([&](InterfaceId id){return Interface{.id=id,.name=name,.methods={}};});
  }
  void add_interface_method(InterfaceId id,StringId name,TypeId type) {
    if(!id.is_valid()||!name.is_valid()||!type.is_valid()) return;
    get_module().interfaces.get(id).methods.push_back({.name=name,.type=type});
  }
  VTableId create_vtable(InterfaceId interface_id,StructId concrete_type) {
    if(!interface_id.is_valid()||!concrete_type.is_valid()) return VTableId::invalid();
    return get_module().vtables.create([&](VTableId id){return VTable{.id=id,.interface_id=interface_id,.concrete_type=concrete_type,.methods={}};});
  }
  void add_vtable_method(VTableId id,FunctionId function_id) {
    if(id.is_valid()&&function_id.is_valid()) get_module().vtables.get(id).methods.push_back(function_id);
  }
  ValueId create_value(TypeId type) {
    if(!type.is_valid()) return ValueId::invalid();
    return get_module().values.create([&](ValueId id){return Value{.id=id,.type=type};});
  }
  template<typename T> ValueId create_constant(TypeId type,T value) {
    auto result=create_value(type);
    if(result.is_valid()) get_module().instructions.create([&](InstructionId id){
      return Instruction{.id=id,.kind=InstructionKind::Constant,.result=result,.operands={},.data=std::move(value)};
    });
    return result;
  }
  Value &get_value(ValueId id){return get_module().values.get(id);}
  Instruction &get_instruction(InstructionId id){return get_module().instructions.get(id);}
  Function &get_function(FunctionId id){return get_module().functions.get(id);}
  Struct &get_struct(StructId id){return get_module().structs.get(id);}
  Interface &get_interface(InterfaceId id){return get_module().interfaces.get(id);}
  VTable &get_vtable(VTableId id){return get_module().vtables.get(id);}
  size_t struct_count(){return get_module().structs.size();}
  size_t function_count(){return get_module().functions.size();}
  size_t interface_count(){return get_module().interfaces.size();}
  size_t vtable_count(){return get_module().vtables.size();}
  size_t value_count(){return get_module().values.size();}
  size_t instruction_count(){return get_module().instructions.size();}
};
} // namespace celestia::ir