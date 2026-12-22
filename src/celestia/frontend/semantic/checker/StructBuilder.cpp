#include "celestia/frontend/ast/declaration/StructDeclaration.hpp"
#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

namespace celestia::semantic {

TypeId TypeChecker::build_struct_type(ast::StructDeclaration *node) {
  assert(node);

  auto &semantic = context.unit.semantic;

  SymbolId symbol_id = semantic.symbol(node);

  if (!symbol_id.is_valid()) {
    error(node, "struct has no resolved symbol");
    return TypeId::invalid();
  }

  TypeId type_id = context.get_env().types.get_or_create(symbol_id, TypeKind::Struct);

  if (!type_id.is_valid()) {
    error(node, "could not create struct type");
    return TypeId::invalid();
  }

  auto &symbol = context.get_env().symbols.get(symbol_id);
  symbol.type = type_id;

  auto &type = context.get_env().types.get(type_id);
  auto &struct_type = static_cast<StructType &>(type);

  struct_type.members.clear();

  if (!build_struct_compositions(node, struct_type)) return TypeId::invalid();

  if (!build_struct_fields(node, struct_type)) return TypeId::invalid();

  return type_id;
}

bool TypeChecker::build_struct_compositions(ast::StructDeclaration *node, StructType &struct_type) {
  assert(node);

  auto &semantic = context.unit.semantic;

  for (auto *composition : node->compositions) {
    if (!composition) continue;

    TypeId composed_type = infer(composition);

    if (!composed_type.is_valid()) {
      error(composition, "could not resolve struct composition type");
      return false;
    }

    semantic.set_type(composition, composed_type);

    const auto &composed = context.get_env().types.get(composed_type);

    if (composed.kind != TypeKind::Struct) {
      error(composition, "struct composition must be a struct");
      return false;
    }

    const auto &composed_struct = static_cast<const StructType &>(composed);

    for (const auto &[name, member_type] : composed_struct.members) {
      if (struct_type.has_member(name)) {
        error(composition, "duplicate field '" + name + "'");
        return false;
      }

      struct_type.add_member(name, member_type);
    }
  }

  return true;
}

bool TypeChecker::build_struct_fields(ast::StructDeclaration *node, StructType &struct_type) {
  assert(node);

  auto &semantic = context.unit.semantic;

  for (auto *field : node->fields) {
    if (!field) continue;

    if (!field->name) {
      error(field, "struct field has no name");
      return false;
    }

    const auto &name = field->name->str;

    if (struct_type.has_member(name)) {
      error(field, "duplicate field '" + name + "'");
      return false;
    }

    if (!field->type) {
      error(field, "field '" + name + "' has no type");
      return false;
    }

    TypeId field_type = resolve_type(field->type);

    if (!field_type.is_valid()) {
      error(field, "could not resolve field type");
      return false;
    }

    semantic.set_type(field->type, field_type);
    struct_type.add_member(name, field_type);
  }

  return true;
}
} // namespace celestia::semantic