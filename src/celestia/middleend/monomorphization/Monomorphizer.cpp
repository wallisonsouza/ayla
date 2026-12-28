#include "celestia/middleend/monomorphization/Monomorphizer.hpp"

#include <algorithm>
#include <string>
#include <type_traits>
#include <utility>
#include <unordered_map>

namespace celestia::monomorphization {
namespace {

using TypeMap = std::unordered_map<semantic::TypeId, semantic::TypeId>;
using SymbolMap = std::unordered_map<semantic::SymbolId, semantic::SymbolId>;

semantic::TypeId type_of(const hir::HIR &program, hir::TypeExprId id) {
  if (!id.is_valid()) return semantic::TypeId::invalid();
  return std::visit([](const auto &node) { return node.type; }, program.types.get(id));
}

semantic::TypeId substitute_type(semantic::TypeId id, TypeMap &substitutions,
                                 semantic::TypeManager &types) {
  if (!id.is_valid()) return id;
  if (const auto found = substitutions.find(id); found != substitutions.end())
    return found->second;

  const auto &type = types.get(id);
  if (type.kind == semantic::TypeKind::GenericInstance) {
    const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
    std::vector<semantic::TypeId> arguments;
    arguments.reserve(instance.arguments.size());
    bool changed = false;
    for (const auto argument : instance.arguments) {
      const auto replacement = substitute_type(argument, substitutions, types);
      changed |= replacement != argument;
      arguments.push_back(replacement);
    }
    if (changed) return types.get_or_create_generic_instance(instance.constructor, arguments);
  } else if (type.kind == semantic::TypeKind::Function) {
    const auto &function = static_cast<const semantic::FunctionType &>(type);
    std::vector<semantic::TypeId> parameters;
    parameters.reserve(function.params.size());
    bool changed = false;
    for (const auto parameter : function.params) {
      const auto replacement = substitute_type(parameter, substitutions, types);
      changed |= replacement != parameter;
      parameters.push_back(replacement);
    }
    const auto result = substitute_type(function.return_type, substitutions, types);
    changed |= result != function.return_type;
    if (changed) return types.create_function(std::move(parameters), result);
  }
  return id;
}

struct Cloner {
  hir::HIR &hir;
  semantic::TypeManager &types;
  semantic::SymbolManager &symbols;
  semantic::ScopeManager &scopes;
  TypeMap &type_substitutions;
  semantic::ScopeId root_scope = semantic::ScopeId::invalid();
  SymbolMap symbol_substitutions;
  std::unordered_map<semantic::ScopeId, semantic::ScopeId> scope_substitutions;

  semantic::ScopeId clone_scope(semantic::ScopeId id) {
    if (!id.is_valid()) return id;
    if (const auto found = scope_substitutions.find(id); found != scope_substitutions.end())
      return found->second;

    const auto &source = scopes.get(id);
    const auto parent = id == root_scope ? source.parent : clone_scope(source.parent);
    const auto replacement = scopes.create_scope(source.kind, parent);
    scope_substitutions.emplace(id, replacement);
    return replacement;
  }

  void populate_cloned_scopes() {
    for (const auto &[source_id, target_id] : scope_substitutions) {
      const auto &source = scopes.get(source_id);
      auto &target = scopes.get(target_id);
      for (const auto &[name, source_symbol] : source.symbols.entries()) {
        if (const auto found = symbol_substitutions.find(source_symbol);
            found != symbol_substitutions.end())
          target.symbols.insert(name, found->second);
      }
    }
  }

  semantic::TypeId type(semantic::TypeId id) {
    return substitute_type(id, type_substitutions, types);
  }

  semantic::SymbolId symbol(semantic::SymbolId id) const {
    const auto found = symbol_substitutions.find(id);
    return found == symbol_substitutions.end() ? id : found->second;
  }

  semantic::SymbolId clone_symbol(semantic::SymbolId id, semantic::SymbolKind fallback) {
    if (!id.is_valid()) return id;
    if (const auto found = symbol_substitutions.find(id); found != symbol_substitutions.end())
      return found->second;
    const auto &source = symbols.get(id);
    const auto name = source.name;
    const auto kind = source.kind;
    const auto module = source.module;
    const auto original_type = source.type;
    const auto replacement = symbols.create_symbol(name, kind, false);
    auto &created = symbols.get(replacement);
    created.module = module;
    created.type = type(original_type);
    symbol_substitutions.emplace(id, replacement);
    (void)fallback;
    return replacement;
  }

  hir::TypeExprId concrete_type_expression(semantic::TypeId id) {
    if (!id.is_valid()) return {};

    const auto &resolved = types.get(id);
    if (resolved.kind == semantic::TypeKind::Primitive) {
      const auto &primitive = static_cast<const semantic::PrimitiveType &>(resolved);
      hir::NamedType named;
      named.type = id;
      named.name.text = std::string(semantic::primitive_kind_name(primitive.primitive));
      return hir.types.add(std::move(named));
    }

    if (resolved.kind == semantic::TypeKind::Struct ||
        resolved.kind == semantic::TypeKind::Enum) {
      const auto symbol_id = resolved.kind == semantic::TypeKind::Struct
          ? static_cast<const semantic::StructType &>(resolved).symbol
          : static_cast<const semantic::EnumType &>(resolved).symbol;
      hir::NamedType named;
      named.symbol = symbol_id;
      named.type = id;
      named.name.text = symbols.get(symbol_id).name;
      return hir.types.add(std::move(named));
    }

    if (resolved.kind == semantic::TypeKind::GenericInstance) {
      const auto &instance = static_cast<const semantic::GenericInstanceType &>(resolved);
      const auto &constructor = types.get(instance.constructor);
      if (constructor.kind == semantic::TypeKind::Generic) {
        const auto constructor_symbol =
            static_cast<const semantic::GenericDeclarationType &>(constructor).symbol;
        hir::GenericType generic;
        generic.symbol = constructor_symbol;
        generic.type = id;
        generic.name.text = symbols.get(constructor_symbol).name;
        generic.arguments.reserve(instance.arguments.size());
        for (const auto argument : instance.arguments)
          generic.arguments.push_back(concrete_type_expression(argument));
        return hir.types.add(std::move(generic));
      }
    }

    hir::NamedType fallback;
    fallback.type = id;
    fallback.name.text = resolved.to_string();
    return hir.types.add(std::move(fallback));
  }

  hir::TypeExprId clone_type_expression(hir::TypeExprId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.types.get(id);
    return std::visit([&](const auto &node) -> hir::TypeExprId {
      using T = std::decay_t<decltype(node)>;
      if constexpr (std::is_same_v<T, hir::NamedType>) {
        const auto replacement = type(node.type);
        if (replacement != node.type)
          return concrete_type_expression(replacement);

        auto copy = node;
        copy.type = replacement;
        return hir.types.add(std::move(copy));
      } else {
        auto copy = node;
        copy.type = type(node.type);
        if constexpr (std::is_same_v<T, hir::GenericType>) {
          for (auto &argument : copy.arguments)
            argument = clone_type_expression(argument);
        } else if constexpr (std::is_same_v<T, hir::FunctionType>) {
          for (auto &parameter : copy.parameters)
            parameter = clone_type_expression(parameter);
          copy.return_type = clone_type_expression(node.return_type);
        }
        return hir.types.add(std::move(copy));
      }
    }, source);
  }

  hir::PatternId clone_pattern(hir::PatternId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.patterns.get(id);
    return std::visit([&](const auto &node) -> hir::PatternId {
      using T = std::decay_t<decltype(node)>;
      auto copy = node;
      if constexpr (std::is_same_v<T, hir::NamedPattern>) {
        copy.type = type(node.type);
        copy.symbol = clone_symbol(node.symbol, semantic::SymbolKind::Variable);
        copy.annotation = clone_type_expression(node.annotation);
      } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
        copy.type = type(node.type);
        copy.symbol = symbol(node.symbol);
        for (auto &argument : copy.arguments) argument = clone_pattern(argument);
      }
      return hir.patterns.add(std::move(copy));
    }, source);
  }

  hir::StmtId clone_statement(hir::StmtId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.statements.get(id);
    return std::visit([&](const auto &node) -> hir::StmtId {
      auto copy = node;
      using T = std::decay_t<decltype(node)>;
      if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
        copy.expression = clone_expression(node.expression);
      else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
        copy.value = clone_expression(node.value);
      return hir.statements.add(std::move(copy));
    }, source);
  }

  hir::DeclId clone_declaration(hir::DeclId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.declarations.get(id);
    if (const auto *variable = std::get_if<hir::VariableDeclaration>(&source)) {
      auto copy = *variable;
      copy.pattern = clone_pattern(variable->pattern);
      copy.initializer = clone_expression(variable->initializer);
      return hir.declarations.add(std::move(copy));
    }
    return id;
  }

  hir::ExprId clone_expression(hir::ExprId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.expressions.get(id);
    return std::visit([&](const auto &node) -> hir::ExprId {
      using T = std::decay_t<decltype(node)>;
      auto copy = node;
      if constexpr (requires { copy.type; }) copy.type = type(node.type);

      if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
        copy.symbol = symbol(node.symbol);
      } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
        copy.lhs = clone_expression(node.lhs); copy.rhs = clone_expression(node.rhs);
      } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
        copy.operand = clone_expression(node.operand);
      } else if constexpr (std::is_same_v<T, hir::GenericApplicationExpression>) {
        copy.expression = clone_expression(node.expression);
        for (auto &argument : copy.arguments)
          argument = clone_type_expression(argument);
      } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
        copy.callee = clone_expression(node.callee);
        for (auto &argument : copy.arguments) argument = clone_expression(argument);
        copy.symbol = symbol(node.symbol);
      } else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
        copy.target = clone_expression(node.target); copy.value = clone_expression(node.value);
      } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
        copy.base = clone_expression(node.base); copy.symbol = symbol(node.symbol);
      } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
        copy.base = clone_expression(node.base); copy.index = clone_expression(node.index);
      } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
        copy.condition = clone_expression(node.condition);
        copy.then_branch = clone_expression(node.then_branch);
        copy.else_branch = clone_expression(node.else_branch);
      } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
        copy.condition = clone_expression(node.condition); copy.body = clone_expression(node.body);
      } else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
        for (auto &item : copy.items) {
          std::visit([&](auto &item_id) {
            using I = std::decay_t<decltype(item_id)>;
            if constexpr (std::is_same_v<I, hir::DeclId>) item_id = clone_declaration(item_id);
            else if constexpr (std::is_same_v<I, hir::StmtId>) item_id = clone_statement(item_id);
            else item_id = clone_expression(item_id);
          }, item.value);
        }
        copy.value = clone_expression(node.value);
        copy.scope = clone_scope(node.scope);
      } else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
        for (auto &element : copy.elements) element = clone_expression(element);
      } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
        for (auto &field : copy.fields) {
          field.key = clone_expression(field.key); field.value = clone_expression(field.value);
        }
      } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
        copy.type_expression = clone_type_expression(node.type_expression);
        for (auto &field : copy.fields) {
          field.symbol = symbol(field.symbol); field.value = clone_expression(field.value);
        }
      } else if constexpr (std::is_same_v<T, hir::EnumVariantExpression>) {
        copy.symbol = symbol(node.symbol);
        for (auto &argument : copy.arguments) argument = clone_expression(argument);
      } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
        copy.value = clone_expression(node.value);
        for (auto &arm : copy.arms) {
          arm.pattern = clone_pattern(arm.pattern); arm.body = clone_expression(arm.body);
          arm.scope = clone_scope(arm.scope);
        }
      }
      return hir.expressions.add(std::move(copy));
    }, source);
  }
};

using InstantiationKey = std::string;

InstantiationKey key_for(semantic::SymbolId function, const std::vector<semantic::TypeId> &arguments) {
  std::string key = std::to_string(function.index());
  for (const auto argument : arguments) key += ":" + std::to_string(argument.index());
  return key;
}

semantic::SymbolId generic_callee(const hir::HIR &program, hir::ExprId id) {
  if (!id.is_valid()) return semantic::SymbolId::invalid();
  const auto *identifier = std::get_if<hir::IdentifierExpression>(&program.expressions.get(id));
  return identifier ? identifier->symbol : semantic::SymbolId::invalid();
}

bool find_function(hir::HIR &program, hir::DeclId id, semantic::SymbolId symbol,
                   hir::FunctionDeclaration &result, hir::DeclId &owner) {
  auto &declaration = program.declarations.get(id);
  if (auto *module = std::get_if<hir::ModuleDeclaration>(&declaration)) {
    for (const auto child : module->declarations) {
      if (find_function(program, child, symbol, result, owner)) {
        if (!owner.is_valid()) owner = id;
        return true;
      }
    }
  } else if (auto *function = std::get_if<hir::FunctionDeclaration>(&declaration)) {
    if (function->symbol == symbol) {
      result = *function;
      return true;
    }
  }
  return false;
}

} // namespace

void Monomorphizer::run(hir::HIR &program, CompilerEnvironment &environment) const {
  program.generic_instantiations.clear();

  // Index generic applications before adding cloned expressions to the arenas.
  const auto expression_count = program.expressions.size();
  for (std::size_t i = 0; i < expression_count; ++i) {
    const auto &expression = program.expressions.get(hir::ExprId{static_cast<uint32_t>(i)});
    const auto *application = std::get_if<hir::GenericApplicationExpression>(&expression);
    if (!application) continue;
    const auto function = generic_callee(program, application->expression);
    if (!function.is_valid()) continue;

    std::vector<semantic::TypeId> arguments;
    bool complete = true;
    for (const auto argument : application->arguments) {
      const auto resolved = type_of(program, argument);
      if (!resolved.is_valid()) { complete = false; break; }
      arguments.push_back(resolved);
    }
    if (!complete || arguments.empty()) continue;

    const auto key = key_for(function, arguments);
    const auto found = std::find_if(program.generic_instantiations.begin(),
                                    program.generic_instantiations.end(),
      [&](const auto &entry) { return key_for(entry.function, entry.arguments) == key; });
    if (found == program.generic_instantiations.end())
      program.generic_instantiations.push_back({.function=function, .arguments=std::move(arguments)});
  }

  std::unordered_map<InstantiationKey, semantic::SymbolId> specialized;

  for (auto &instantiation : program.generic_instantiations) {
    hir::FunctionDeclaration original;
    hir::DeclId owner = hir::DeclId::invalid();
    bool located = false;
    for (const auto root : program.root_modules) {
      if (find_function(program, root, instantiation.function, original, owner)) {
        located = true;
        break;
      }
    }
    if (!located || !owner.is_valid()) continue;

    TypeMap substitutions;
    for (std::size_t i = 0; i < original.generic_parameters.size() && i < instantiation.arguments.size(); ++i)
      substitutions[original.generic_parameters[i].type] = instantiation.arguments[i];

    const auto &source_type = environment.types.get(original.type);
    if (source_type.kind != semantic::TypeKind::Function) continue;
    const auto &function_type = static_cast<const semantic::FunctionType &>(source_type);
    std::vector<semantic::TypeId> parameter_types;
    for (const auto parameter : function_type.params)
      parameter_types.push_back(substitute_type(parameter, substitutions, environment.types));
    const auto return_type = substitute_type(function_type.return_type, substitutions, environment.types);
    const auto concrete_type = environment.types.create_function(std::move(parameter_types), return_type);

    const auto original_module = environment.symbols.get(original.symbol).module;
    std::string specialized_name = original.name.text + "__mono";
    for (const auto argument : instantiation.arguments)
      specialized_name += "_" + std::to_string(argument.index());
    const auto new_symbol = environment.symbols.create_symbol(
        specialized_name, semantic::SymbolKind::Function, false);
    auto &symbol = environment.symbols.get(new_symbol);
    symbol.module = original_module;
    symbol.type = concrete_type;

    Cloner cloner{program, environment.types, environment.symbols, environment.scopes, substitutions, original.scope, {}, {}};
    auto clone = original;
    clone.symbol = new_symbol;
    clone.type = concrete_type;
    clone.scope = cloner.clone_scope(original.scope);
    clone.name.text = specialized_name;
    clone.generic_parameters.clear();
    clone.return_type = cloner.clone_type_expression(original.return_type);
    clone.parameters.clear();
    for (const auto parameter : original.parameters)
      clone.parameters.push_back(cloner.clone_pattern(parameter));
    clone.body = cloner.clone_expression(original.body);
    cloner.populate_cloned_scopes();

    const auto declaration_id = program.declarations.add(std::move(clone));
    if (auto *owner_module = std::get_if<hir::ModuleDeclaration>(&program.declarations.get(owner)))
      owner_module->declarations.push_back(declaration_id);
    instantiation.specialized_symbol = new_symbol;
    instantiation.specialized_declaration = declaration_id;
    specialized.emplace(key_for(instantiation.function, instantiation.arguments), new_symbol);
  }

  // Point each checked generic call at its concrete declaration. The generic
  // application node remains in HIR for diagnostics and debug output.
  const auto rewritten_count = program.expressions.size();
  for (std::size_t i = 0; i < rewritten_count; ++i) {
    auto &expression = program.expressions.get(hir::ExprId{static_cast<uint32_t>(i)});
    auto *call = std::get_if<hir::CallExpression>(&expression);
    if (!call || !call->callee.is_valid()) continue;
    const auto *application = std::get_if<hir::GenericApplicationExpression>(
        &program.expressions.get(call->callee));
    if (!application) continue;
    const auto function = generic_callee(program, application->expression);
    if (!function.is_valid()) continue;
    std::vector<semantic::TypeId> arguments;
    for (const auto argument : application->arguments)
      arguments.push_back(type_of(program, argument));
    const auto found = specialized.find(key_for(function, arguments));
    if (found != specialized.end()) call->symbol = found->second;
  }
}

} // namespace celestia::monomorphization
