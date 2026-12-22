#pragma once

#include "celestia/compiler/TypeManager.hpp"
#include "celestia/compiler/UnitManager.hpp"
#include "celestia/core/managers/source_manager.hpp"
#include "celestia/frontend/language/LanguageDefinition.hpp"
#include "celestia/frontend/semantic/module/ModuleIndex.hpp"
#include "celestia/frontend/semantic/module/ModuleManager.hpp"
#include "celestia/frontend/semantic/scope/ScopeManager.hpp"
#include "celestia/frontend/semantic/symbol/SymbolManager.hpp"

struct BuiltinTypes {
  celestia::semantic::TypeId int_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId uint_type = celestia::semantic::TypeId::invalid();

  celestia::semantic::TypeId int8_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId int16_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId int32_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId int64_type = celestia::semantic::TypeId::invalid();

  celestia::semantic::TypeId uint8_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId uint16_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId uint32_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId uint64_type = celestia::semantic::TypeId::invalid();

  celestia::semantic::TypeId f32_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId f64_type = celestia::semantic::TypeId::invalid();

  celestia::semantic::TypeId bool_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId char_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId string_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId void_type = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId never_type = celestia::semantic::TypeId::invalid();
};

struct BuiltinConstructors {
  celestia::semantic::TypeId array_constructor = celestia::semantic::TypeId ::invalid();
  celestia::semantic::TypeId map_constructor = celestia::semantic::TypeId ::invalid();
  celestia::semantic::TypeId set_constructor = celestia::semantic::TypeId ::invalid();
  celestia::semantic::TypeId ref_constructor = celestia::semantic::TypeId ::invalid();
};

struct CompilerEnvironment {

  std::filesystem::path root;

  celestia::LanguageDefinition language;

  SymbolManager symbols;

  celestia::semantic::ModuleManager modules;

  TypeManager types;

  SourceManager sources;

  BuiltinTypes builtins;

  ModuleIndex index;

  UnitManager units;

  ScopeManager scopes;

  BuiltinConstructors constructors;

  celestia::semantic::ModuleId builtin_module;

  CompilerEnvironment() {

    builtin_module = modules.register_module("builtin");

    auto &module = modules.get(builtin_module);

    auto scope = scopes.create_scope(core::ScopeKind::Module, celestia::semantic::ScopeId::invalid());

    module.set_scope(scope);
  }
};