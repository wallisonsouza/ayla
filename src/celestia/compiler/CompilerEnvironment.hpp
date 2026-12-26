#pragma once

#include "celestia/compiler/UnitManager.hpp"
#include "celestia/core/source/SourceManager.hpp"
#include "celestia/frontend/language/LanguageDefinition.hpp"
#include "celestia/frontend/semantic/SemanticLinks.hpp"
#include "celestia/frontend/semantic/scope/ScopeManager.hpp"
#include "celestia/frontend/semantic/symbol/SymbolManager.hpp"
#include "celestia/frontend/semantic/types/TypeManager.hpp"
#include "celestia/module/ModuleIndex.hpp"
#include "celestia/module/ModuleManager.hpp"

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
  celestia::semantic::TypeId array_constructor = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId map_constructor = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId set_constructor = celestia::semantic::TypeId::invalid();
  celestia::semantic::TypeId ref_constructor = celestia::semantic::TypeId::invalid();
};

struct CompilerEnvironment {

  std::filesystem::path root;

  celestia::LanguageDefinition language;

  celestia::module::ModuleManager modules;
  celestia::module::ModuleIndex index;
  celestia::module::ModuleId builtin_module;

  SourceManager sources;

  BuiltinTypes builtins;

  UnitManager units;

  celestia::semantic::SymbolManager symbols;
  celestia::semantic::ScopeManager scopes;
  celestia::semantic::SemanticLinks semantic_links;
  celestia::semantic::TypeManager types;

  BuiltinConstructors constructors;

  CompilerEnvironment() {

    builtin_module = modules.register_module("builtin");

    // auto &module = modules.get(builtin_module);

    // auto scope = scopes.create_scope(core::ScopeKind::Module, celestia::semantic::ScopeId::invalid());

    // module.set_scope(scope);
  }
};