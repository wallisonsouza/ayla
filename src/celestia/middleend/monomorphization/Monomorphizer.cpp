#include "celestia/middleend/monomorphization/Monomorphizer.hpp"
#include "celestia/diagnostic/Diagnostic.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace celestia::monomorphization {
namespace {

using TypeMap = std::unordered_map<semantic::TypeId, semantic::TypeId>;
using SymbolMap = std::unordered_map<semantic::SymbolId, semantic::SymbolId>;

struct SpecializationKey {
  semantic::SymbolId function = semantic::SymbolId::invalid();
  std::vector<semantic::TypeId> arguments;
  bool operator==(const SpecializationKey &) const = default;
};

struct SpecializationKeyHash {
  std::size_t operator()(const SpecializationKey &key) const noexcept {
    std::size_t hash = std::hash<uint32_t>{}(key.function.index());
    for (const auto argument : key.arguments) {
      const auto value = std::hash<uint32_t>{}(argument.index());
      hash ^= value + 0x9e3779b9u + (hash << 6) + (hash >> 2);
    }
    return hash;
  }
};

using InstantiationKey = SpecializationKey;
using InstantiationChainEntry = std::pair<semantic::SymbolId, std::vector<semantic::TypeId>>;
using InstantiationChain = std::vector<InstantiationChainEntry>;
using InstantiationAncestry = std::unordered_map<InstantiationKey, InstantiationChain, SpecializationKeyHash>;

enum class AddInstantiationResult { Ignored, Added, RejectedGrowing };

struct StableHasher {
  uint64_t value = 14695981039346656037ull;

  void add_u64(uint64_t data) {
    for (int i = 0; i < 8; ++i) {
      value ^= static_cast<uint8_t>(data & 0xff);
      value *= 1099511628211ull;
      data >>= 8;
    }
  }

  void add_string(std::string_view text) {
    add_u64(text.size());
    for (const unsigned char byte : text) {
      value ^= byte;
      value *= 1099511628211ull;
    }
  }
};

void hash_module(StableHasher &hasher, const CompilerEnvironment &environment, module::ModuleId id) {
  if (!id.is_valid()) {
    hasher.add_u64(0);
    return;
  }
  const auto &entry = environment.modules.get(id);
  hash_module(hasher, environment, entry.parent_id());
  hasher.add_u64(1);
  hasher.add_string(entry.name());
}

void hash_symbol(StableHasher &hasher, const semantic::Symbol &symbol, const CompilerEnvironment &environment) {
  hash_module(hasher, environment, symbol.module);
  hasher.add_string(symbol.name);
}

void hash_type(StableHasher &hasher, semantic::TypeId id, const CompilerEnvironment &environment) {
  if (!id.is_valid()) {
    hasher.add_u64(0);
    return;
  }
  const auto &type = environment.types.get(id);
  hasher.add_u64(static_cast<uint64_t>(type.kind) + 1);
  switch (type.kind) {
  case semantic::TypeKind::Primitive: {
    const auto &primitive = static_cast<const semantic::PrimitiveType &>(type);
    hasher.add_u64(static_cast<uint64_t>(primitive.primitive));
    break;
  }
  case semantic::TypeKind::Struct: {
    const auto symbol_id = static_cast<const semantic::StructType &>(type).symbol;
    hash_symbol(hasher, environment.symbols.get(symbol_id), environment);
    break;
  }
  case semantic::TypeKind::Enum: {
    const auto symbol_id = static_cast<const semantic::EnumType &>(type).symbol;
    hash_symbol(hasher, environment.symbols.get(symbol_id), environment);
    break;
  }
  case semantic::TypeKind::Capability: {
    const auto symbol_id = static_cast<const semantic::CapabilityType &>(type).symbol;
    hash_symbol(hasher, environment.symbols.get(symbol_id), environment);
    break;
  }
  case semantic::TypeKind::GenericInstance: {
    const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
    hash_type(hasher, instance.constructor, environment);
    hasher.add_u64(instance.arguments.size());
    for (const auto argument : instance.arguments) hash_type(hasher, argument, environment);
    break;
  }
  case semantic::TypeKind::Function: {
    const auto &function = static_cast<const semantic::FunctionType &>(type);
    hasher.add_u64(function.params.size());
    for (const auto parameter : function.params) hash_type(hasher, parameter, environment);
    hash_type(hasher, function.return_type, environment);
    break;
  }
  case semantic::TypeKind::Generic: {
    const auto &parameter = static_cast<const semantic::GenericParameterType &>(type);
    hash_symbol(hasher, environment.symbols.get(parameter.symbol), environment);
    break;
  }
  case semantic::TypeKind::GenericDefinition: {
    const auto &generic = static_cast<const semantic::GenericDeclarationType &>(type);
    hash_symbol(hasher, environment.symbols.get(generic.symbol), environment);
    hasher.add_u64(generic.parameters.size());
    for (const auto parameter : generic.parameters) hash_type(hasher, parameter, environment);
    hash_type(hasher, generic.definition, environment);
    break;
  }
  }
}

uint64_t specialization_hash(semantic::SymbolId function,
                            const std::vector<semantic::TypeId> &arguments,
                            const CompilerEnvironment &environment) {
  StableHasher hasher;
  const auto &function_symbol = environment.symbols.get(function);
  hash_symbol(hasher, function_symbol, environment);
  // Include the generic function signature as well, so same-named overloads
  // in one module cannot produce the same specialization identity.
  hash_type(hasher, function_symbol.type, environment);
  hasher.add_u64(arguments.size());
  for (const auto argument : arguments) hash_type(hasher, argument, environment);
  return hasher.value;
}

std::string display_type_name(semantic::TypeId id, const CompilerEnvironment &environment) {
  if (!id.is_valid()) return "invalid";
  const auto &type = environment.types.get(id);
  if (type.kind == semantic::TypeKind::Primitive) return std::string(semantic::primitive_kind_name(static_cast<const semantic::PrimitiveType &>(type).primitive));
  if (type.kind == semantic::TypeKind::Struct) return environment.symbols.get(static_cast<const semantic::StructType &>(type).symbol).name;
  if (type.kind == semantic::TypeKind::Enum) return environment.symbols.get(static_cast<const semantic::EnumType &>(type).symbol).name;
  if (type.kind == semantic::TypeKind::Capability) return environment.symbols.get(static_cast<const semantic::CapabilityType &>(type).symbol).name;
  if (type.kind == semantic::TypeKind::GenericInstance) {
    const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
    const auto &constructor_type = environment.types.get(instance.constructor);
    if (constructor_type.kind != semantic::TypeKind::GenericDefinition) return "type";
    const auto &symbol = environment.symbols.get(static_cast<const semantic::GenericDeclarationType &>(constructor_type).symbol);
    std::string result = symbol.name + "_";
    for (std::size_t i = 0; i < instance.arguments.size(); ++i) {
      if (i) result += "_";
      result += display_type_name(instance.arguments[i], environment);
    }
    return result;
  }
  if (type.kind == semantic::TypeKind::Function) return "function";
  return "type";
}

std::string hex_hash(uint64_t value) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result(16, '0');
  for (int i = 15; i >= 0; --i) {
    result[static_cast<std::size_t>(i)] = digits[value & 0x0f];
    value >>= 4;
  }
  return result;
}

std::string module_path(const CompilerEnvironment &environment, module::ModuleId id) {
  if (!id.is_valid()) return "<no-module>";
  const auto &entry = environment.modules.get(id);
  const auto parent = entry.parent_id();
  if (!parent.is_valid()) return std::string(entry.name());
  return module_path(environment, parent) + "::" + std::string(entry.name());
}

std::string debug_specialization_name(const hir::FunctionDeclaration &function,
                                      const std::vector<semantic::TypeId> &arguments,
                                      const CompilerEnvironment &environment) {
  const auto &symbol = environment.symbols.get(function.symbol);
  std::string result = module_path(environment, symbol.module) + "::" + function.name.text + "<";
  for (std::size_t i = 0; i < arguments.size(); ++i) {
    if (i) result += ", ";
    result += display_type_name(arguments[i], environment);
  }
  return result + ">";
}

std::string make_specialized_name(const hir::FunctionDeclaration &function,
                                  const std::vector<semantic::TypeId> &arguments,
                                  const CompilerEnvironment &environment) {
  return hex_hash(specialization_hash(function.symbol, arguments, environment));
}

semantic::TypeId type_of(const hir::HIR &program, hir::TypeExprId id) {
  if (!id.is_valid()) return semantic::TypeId::invalid();
  return std::visit([](const auto &node) { return node.type; }, program.types.get(id));
}

semantic::TypeId substitute_type(semantic::TypeId id, TypeMap &substitutions, semantic::TypeManager &types) {
  if (!id.is_valid()) return id;
  if (const auto found = substitutions.find(id); found != substitutions.end()) return found->second;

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
    if (const auto found = scope_substitutions.find(id); found != scope_substitutions.end()) return found->second;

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
        if (const auto found = symbol_substitutions.find(source_symbol); found != symbol_substitutions.end()) target.symbols.insert(name, found->second);
      }
    }
  }

  semantic::TypeId type(semantic::TypeId id) { return substitute_type(id, type_substitutions, types); }

  semantic::SymbolId symbol(semantic::SymbolId id) const {
    const auto found = symbol_substitutions.find(id);
    return found == symbol_substitutions.end() ? id : found->second;
  }

  semantic::SymbolId clone_symbol(semantic::SymbolId id, semantic::SymbolKind fallback) {
    if (!id.is_valid()) return id;
    if (const auto found = symbol_substitutions.find(id); found != symbol_substitutions.end()) return found->second;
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
      named.path.segments.push_back(hir::Name{.text = std::string(semantic::primitive_kind_name(primitive.primitive))});
      return hir.types.add(std::move(named));
    }

    if (resolved.kind == semantic::TypeKind::Struct || resolved.kind == semantic::TypeKind::Enum) {
      const auto symbol_id = resolved.kind == semantic::TypeKind::Struct ? static_cast<const semantic::StructType &>(resolved).symbol : static_cast<const semantic::EnumType &>(resolved).symbol;
      hir::NamedType named;
      named.symbol = symbol_id;
      named.type = id;
      named.path.segments.push_back(hir::Name{.text = symbols.get(symbol_id).name});
      return hir.types.add(std::move(named));
    }

    if (resolved.kind == semantic::TypeKind::GenericInstance) {
      const auto &instance = static_cast<const semantic::GenericInstanceType &>(resolved);
      const auto &constructor = types.get(instance.constructor);
      if (constructor.kind == semantic::TypeKind::GenericDefinition) {
        const auto constructor_symbol = static_cast<const semantic::GenericDeclarationType &>(constructor).symbol;
        hir::GenericType generic;
        generic.symbol = constructor_symbol;
        generic.type = id;
        generic.path.segments.push_back(hir::Name{.text = symbols.get(constructor_symbol).name});
        generic.arguments.reserve(instance.arguments.size());
        for (const auto argument : instance.arguments) generic.arguments.push_back(concrete_type_expression(argument));
        return hir.types.add(std::move(generic));
      }
    }

    hir::NamedType fallback;
    fallback.type = id;
    fallback.path.segments.push_back(hir::Name{.text = resolved.to_string()});
    return hir.types.add(std::move(fallback));
  }

  hir::TypeExprId clone_type_expression(hir::TypeExprId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.types.get(id);
    return std::visit(
        [&](const auto &node) -> hir::TypeExprId {
          using T = std::decay_t<decltype(node)>;
          if constexpr (std::is_same_v<T, hir::NamedType>) {
            const auto replacement = type(node.type);
            if (replacement != node.type) return concrete_type_expression(replacement);

            auto copy = node;
            copy.type = replacement;
            return hir.types.add(std::move(copy));
          } else {
            auto copy = node;
            copy.type = type(node.type);
            if constexpr (std::is_same_v<T, hir::GenericType>) {
              for (auto &argument : copy.arguments) argument = clone_type_expression(argument);
            } else if constexpr (std::is_same_v<T, hir::FunctionType>) {
              for (auto &parameter : copy.parameters) parameter = clone_type_expression(parameter);
              copy.return_type = clone_type_expression(node.return_type);
            }
            return hir.types.add(std::move(copy));
          }
        },
        source);
  }

  hir::PatternId clone_pattern(hir::PatternId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.patterns.get(id);
    return std::visit(
        [&](const auto &node) -> hir::PatternId {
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
          } else if constexpr (std::is_same_v<T, hir::SelfPattern>) {
            copy.type = type(node.type);
          }
          return hir.patterns.add(std::move(copy));
        },
        source);
  }

  hir::StmtId clone_statement(hir::StmtId id) {
    if (!id.is_valid()) return id;
    const auto source = hir.statements.get(id);
    return std::visit(
        [&](const auto &node) -> hir::StmtId {
          auto copy = node;
          using T = std::decay_t<decltype(node)>;
          if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
            copy.expression = clone_expression(node.expression);
          else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
            copy.value = clone_expression(node.value);
          return hir.statements.add(std::move(copy));
        },
        source);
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
    return std::visit(
        [&](const auto &node) -> hir::ExprId {
          using T = std::decay_t<decltype(node)>;
          auto copy = node;
          if constexpr (requires { copy.type; }) copy.type = type(node.type);

          if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
            copy.symbol = symbol(node.symbol);
          } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
            copy.lhs = clone_expression(node.lhs);
            copy.rhs = clone_expression(node.rhs);
          } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
            copy.operand = clone_expression(node.operand);
          } else if constexpr (std::is_same_v<T, hir::GenericApplicationExpression>) {
            copy.expression = clone_expression(node.expression);
            for (auto &argument : copy.arguments) argument = clone_type_expression(argument);
          } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
            copy.callee = clone_expression(node.callee);
            for (auto &argument : copy.arguments) argument = clone_expression(argument);
            copy.symbol = symbol(node.symbol);
            for (auto &argument : copy.inferred_generic_arguments) argument = type(argument);
          } else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
            copy.target = clone_expression(node.target);
            copy.value = clone_expression(node.value);
          } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
            copy.base = clone_expression(node.base);
            copy.symbol = symbol(node.symbol);
            for (auto &argument : copy.inferred_generic_arguments) argument = type(argument);
          } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
            copy.base = clone_expression(node.base);
            copy.index = clone_expression(node.index);
          } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
            copy.condition = clone_expression(node.condition);
            copy.then_branch = clone_expression(node.then_branch);
            copy.else_branch = clone_expression(node.else_branch);
          } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
            copy.condition = clone_expression(node.condition);
            copy.body = clone_expression(node.body);
          } else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
            for (auto &item : copy.items) {
              std::visit(
                  [&](auto &item_id) {
                    using I = std::decay_t<decltype(item_id)>;
                    if constexpr (std::is_same_v<I, hir::DeclId>)
                      item_id = clone_declaration(item_id);
                    else if constexpr (std::is_same_v<I, hir::StmtId>)
                      item_id = clone_statement(item_id);
                    else
                      item_id = clone_expression(item_id);
                  },
                  item.value);
            }
            copy.value = clone_expression(node.value);
            copy.scope = clone_scope(node.scope);
          } else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
            for (auto &element : copy.elements) element = clone_expression(element);
          } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
            for (auto &field : copy.fields) {
              field.key = clone_expression(field.key);
              field.value = clone_expression(field.value);
            }
          } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
            copy.type_expression = clone_type_expression(node.type_expression);
            for (auto &field : copy.fields) {
              field.symbol = symbol(field.symbol);
              field.value = clone_expression(field.value);
            }
          } else if constexpr (std::is_same_v<T, hir::EnumVariantExpression>) {
            copy.symbol = symbol(node.symbol);
            for (auto &argument : copy.arguments) argument = clone_expression(argument);
          } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
            copy.value = clone_expression(node.value);
            for (auto &arm : copy.arms) {
              arm.pattern = clone_pattern(arm.pattern);
              arm.body = clone_expression(arm.body);
              arm.scope = clone_scope(arm.scope);
            }
          }
          return hir.expressions.add(std::move(copy));
        },
        source);
  }
};

InstantiationKey key_for(semantic::SymbolId function, const std::vector<semantic::TypeId> &arguments) {
  return InstantiationKey{.function = function, .arguments = arguments};
}

semantic::SymbolId generic_callee(const hir::HIR &program, hir::ExprId id) {
  if (!id.is_valid()) return semantic::SymbolId::invalid();
  const auto *identifier = std::get_if<hir::IdentifierExpression>(&program.expressions.get(id));
  return identifier ? identifier->symbol : semantic::SymbolId::invalid();
}

bool is_concrete_type(semantic::TypeId id, const semantic::TypeManager &types) {
  if (!id.is_valid()) return false;
  const auto &type = types.get(id);
  if (type.kind == semantic::TypeKind::Generic || type.kind == semantic::TypeKind::GenericDefinition) return false;
  if (type.kind == semantic::TypeKind::GenericInstance) {
    const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
    return std::all_of(instance.arguments.begin(), instance.arguments.end(), [&](semantic::TypeId argument) { return is_concrete_type(argument, types); });
  }
  if (type.kind == semantic::TypeKind::Function) {
    const auto &function = static_cast<const semantic::FunctionType &>(type);
    if (!is_concrete_type(function.return_type, types)) return false;
    return std::all_of(function.params.begin(), function.params.end(), [&](semantic::TypeId parameter) { return is_concrete_type(parameter, types); });
  }
  return true;
}

bool structurally_contains(semantic::TypeId container, semantic::TypeId target, const semantic::TypeManager &types) {
  if (container == target) return true;
  if (!container.is_valid() || !target.is_valid()) return false;
  const auto &type = types.get(container);
  if (type.kind == semantic::TypeKind::GenericInstance) {
    const auto &instance = static_cast<const semantic::GenericInstanceType &>(type);
    return std::any_of(instance.arguments.begin(), instance.arguments.end(), [&](semantic::TypeId argument) { return structurally_contains(argument, target, types); });
  }
  if (type.kind == semantic::TypeKind::Function) {
    const auto &function = static_cast<const semantic::FunctionType &>(type);
    if (structurally_contains(function.return_type, target, types)) return true;
    return std::any_of(function.params.begin(), function.params.end(), [&](semantic::TypeId parameter) { return structurally_contains(parameter, target, types); });
  }
  return false;
}

AddInstantiationResult add_instantiation(hir::HIR &program,
                                         semantic::SymbolId function,
                                         const std::vector<semantic::TypeId> &arguments,
                                         const semantic::TypeManager &types,
                                         const InstantiationChain &ancestry,
                                         InstantiationAncestry &ancestries) {
  if (!function.is_valid() || arguments.empty()) return AddInstantiationResult::Ignored;
  if (!std::all_of(arguments.begin(), arguments.end(), [&](semantic::TypeId argument) { return is_concrete_type(argument, types); })) return AddInstantiationResult::Ignored;

  const auto key = key_for(function, arguments);
  const auto found = std::find_if(program.generic_instantiations.begin(), program.generic_instantiations.end(), [&](const auto &entry) { return key_for(entry.function, entry.arguments) == key; });
  if (found != program.generic_instantiations.end()) return AddInstantiationResult::Ignored;

  // Only compare against actual generic-call ancestors. Two independent calls
  // such as f<Int>() and f<Box<Int>>() are both valid; growth is problematic
  // only when one specialization recursively requests the larger type.
  for (const auto &[ancestor_function, ancestor_arguments] : ancestry) {
    if (ancestor_function != function || ancestor_arguments.size() != arguments.size()) continue;
    bool grows = false;
    for (std::size_t i = 0; i < arguments.size(); ++i) {
      if (arguments[i] != ancestor_arguments[i] && structurally_contains(arguments[i], ancestor_arguments[i], types)) {
        grows = true;
        break;
      }
    }
    if (grows) return AddInstantiationResult::RejectedGrowing;
  }

  program.generic_instantiations.push_back({.function = function, .arguments = arguments});
  ancestries.emplace(key, ancestry);
  return AddInstantiationResult::Added;
}

void collect_instantiations(hir::HIR &source,
                            hir::HIR &destination,
                            std::size_t begin,
                            std::size_t end,
                            const semantic::TypeManager &types,
                            const InstantiationChain &ancestry,
                            InstantiationAncestry &ancestries,
                            compiler::CompilationUnit *source_unit,
                            const CompilerEnvironment &environment) {
  auto report_growth = [&](SourceSlice slice, semantic::SymbolId function, const std::vector<semantic::TypeId> &arguments) {
    if (!source_unit) return;
    const auto &symbol = environment.symbols.get(function);
    std::string chain = symbol.name + "<";
    for (std::size_t i = 0; i < arguments.size(); ++i) {
      if (i) chain += ", ";
      chain += display_type_name(arguments[i], environment);
    }
    chain += ">";
    for (const auto &[ancestor_function, ancestor_arguments] : ancestry) {
      if (ancestor_function != function || ancestor_arguments.size() != arguments.size()) continue;
      chain += " grows from " + symbol.name + "<";
      for (std::size_t i = 0; i < ancestor_arguments.size(); ++i) {
        if (i) chain += ", ";
        chain += display_type_name(ancestor_arguments[i], environment);
      }
      chain += ">";
      break;
    }
    source_unit->diagnostics.report({
        .severity = diagnostic::Severity::Error,
        .code = diagnostic::DiagnosticCode::InvalidType,
        .primary = core::source::SourceLocation{slice, &source_unit->source},
        .arguments = {std::string("infinite generic monomorphization: ") + chain},
        .labels = {diagnostic::label(core::source::SourceLocation{slice, &source_unit->source}, diagnostic::LabelCode::Location)},
    });
  };

  auto add = [&](semantic::SymbolId function, const std::vector<semantic::TypeId> &arguments, SourceSlice slice) {
    const auto result = add_instantiation(destination, function, arguments, types, ancestry, ancestries);
    if (result == AddInstantiationResult::RejectedGrowing) report_growth(slice, function, arguments);
  };
  for (std::size_t i = begin; i < end; ++i) {
    const auto &expression = source.expressions.get(hir::ExprId{static_cast<uint32_t>(i)});
    if (const auto *application = std::get_if<hir::GenericApplicationExpression>(&expression)) {
      const auto function = generic_callee(source, application->expression);
      std::vector<semantic::TypeId> arguments;
      for (const auto argument : application->arguments) arguments.push_back(type_of(source, argument));
      add(function, arguments, application->info.slice);
    } else if (const auto *call = std::get_if<hir::CallExpression>(&expression)) {
      if (call->inferred_generic_arguments.empty()) continue;
      auto function = call->symbol;
      if (!function.is_valid()) function = generic_callee(source, call->callee);
      add(function, call->inferred_generic_arguments, call->info.slice);
    }
  }
}

bool find_function(hir::HIR &program, hir::DeclId id, semantic::SymbolId symbol, hir::FunctionDeclaration &result, hir::DeclId &owner) {
  auto &declaration = program.declarations.get(id);
  if (auto *module = std::get_if<hir::ModuleDeclaration>(&declaration)) {
    for (const auto child : module->declarations) {
      if (find_function(program, child, symbol, result, owner)) {
        if (!owner.is_valid()) owner = id;
        return true;
      }
    }
  } else if (auto *implementation = std::get_if<hir::ImplementationDeclaration>(&declaration)) {
    // Methods are declarations owned by an implementation, not direct module
    // children. They must be discoverable so generic impl methods can be
    // specialized just like generic free functions.
    for (const auto member : implementation->members) {
      if (find_function(program, member, symbol, result, owner)) return true;
    }
  } else if (auto *function = std::get_if<hir::FunctionDeclaration>(&declaration)) {
    if (function->symbol == symbol) {
      result = *function;
      return true;
    }
  }
  return false;
}

bool find_implementation_parameters(hir::HIR &program,
                                    hir::DeclId id,
                                    semantic::SymbolId symbol,
                                    std::vector<hir::GenericParameter> &parameters) {
  auto &declaration = program.declarations.get(id);
  if (auto *module = std::get_if<hir::ModuleDeclaration>(&declaration)) {
    for (const auto child : module->declarations)
      if (find_implementation_parameters(program, child, symbol, parameters)) return true;
  } else if (auto *implementation = std::get_if<hir::ImplementationDeclaration>(&declaration)) {
    for (const auto member_id : implementation->members) {
      if (!member_id.is_valid()) continue;
      const auto *function = std::get_if<hir::FunctionDeclaration>(&program.declarations.get(member_id));
      if (function && function->symbol == symbol) {
        parameters = implementation->generic_parameters;
        return true;
      }
    }
  }
  return false;
}

} // namespace

void Monomorphizer::run(hir::HIR &program, CompilerEnvironment &environment) const {
  program.generic_instantiations.clear();

  // Find the source unit owning this HIR so diagnostics point to the original
  // source file rather than to a synthetic specialization.
  compiler::CompilationUnit *program_unit = nullptr;
  for (const auto &unit : environment.units.all()) {
    if (unit && unit->hir.get() == &program) {
      program_unit = unit.get();
      break;
    }
  }

  // Collect only fully concrete requests. Calls inside generic templates are
  // revisited after cloning, when their type parameters have been substituted.
  InstantiationAncestry ancestries;
  collect_instantiations(program, program, 0, program.expressions.size(), environment.types, {}, ancestries, program_unit, environment);

  std::unordered_map<InstantiationKey, semantic::SymbolId, SpecializationKeyHash> specialized;

  for (std::size_t pending = 0; pending < program.generic_instantiations.size(); ++pending) {
    auto &instantiation = program.generic_instantiations[pending];
    hir::FunctionDeclaration original;
    hir::DeclId owner = hir::DeclId::invalid();
    bool located = false;
    hir::HIR *owner_program = nullptr;
    compiler::CompilationUnit *owner_unit = nullptr;
    for (const auto &unit : environment.units.all()) {
      if (!unit || !unit->hir) continue;
      for (const auto root : unit->hir->root_modules) {
        if (find_function(*unit->hir, root, instantiation.function, original, owner)) {
          located = true;
          owner_program = unit->hir.get();
          owner_unit = unit.get();
          break;
        }
      }
      if (located) break;
    }
    if (!located || !owner.is_valid() || !owner_program) continue;

    std::vector<hir::GenericParameter> generic_parameters = original.generic_parameters;
    if (generic_parameters.empty())
      find_implementation_parameters(*owner_program, owner, instantiation.function, generic_parameters);

    TypeMap substitutions;
    for (std::size_t i = 0; i < generic_parameters.size() && i < instantiation.arguments.size(); ++i)
      substitutions[generic_parameters[i].type] = instantiation.arguments[i];

    const auto &source_type = environment.types.get(original.type);
    semantic::TypeId function_definition = original.type;
    if (source_type.kind == semantic::TypeKind::GenericDefinition) {
      function_definition = static_cast<const semantic::GenericDeclarationType &>(source_type).definition;
    }
    if (!function_definition.is_valid() || environment.types.get(function_definition).kind != semantic::TypeKind::Function) continue;
    const auto &function_type = static_cast<const semantic::FunctionType &>(environment.types.get(function_definition));
    std::vector<semantic::TypeId> parameter_types;
    for (const auto parameter : function_type.params) parameter_types.push_back(substitute_type(parameter, substitutions, environment.types));
    const auto return_type = substitute_type(function_type.return_type, substitutions, environment.types);
    const auto concrete_type = environment.types.create_function(std::move(parameter_types), return_type);

    const auto original_module = environment.symbols.get(original.symbol).module;
    const std::string specialized_name = make_specialized_name(original, instantiation.arguments, environment);
    const std::string debug_name = debug_specialization_name(original, instantiation.arguments, environment);

    // Another compilation unit may request the same specialization. Reuse
    // the declaration already materialized in the owning module.
    if (const auto *owner_module = std::get_if<hir::ModuleDeclaration>(&owner_program->declarations.get(owner))) {
      bool reused = false;
      for (const auto declaration_id : owner_module->declarations) {
        const auto *existing = std::get_if<hir::FunctionDeclaration>(&owner_program->declarations.get(declaration_id));
        if (!existing || existing->name.text != specialized_name) continue;
        instantiation.specialized_symbol = existing->symbol;
        instantiation.specialized_declaration = declaration_id;
        owner_program->specialization_debug_names[existing->symbol] = debug_name;
        specialized.emplace(key_for(instantiation.function, instantiation.arguments), existing->symbol);
        reused = true;
        break;
      }
      if (reused) continue;
    }

    const auto new_symbol = environment.symbols.create_symbol(specialized_name, semantic::SymbolKind::Function, false);
    auto &symbol = environment.symbols.get(new_symbol);
    symbol.module = original_module;
    symbol.type = concrete_type;

    Cloner cloner{*owner_program, environment.types, environment.symbols, environment.scopes, substitutions, original.scope, {}, {}};
    auto clone = original;
    clone.symbol = new_symbol;
    clone.type = concrete_type;
    clone.scope = cloner.clone_scope(original.scope);
    clone.name.text = specialized_name;
    clone.generic_parameters.clear();
    clone.return_type = cloner.clone_type_expression(original.return_type);
    clone.parameters.clear();
    for (const auto parameter : original.parameters) clone.parameters.push_back(cloner.clone_pattern(parameter));
    const auto cloned_expression_begin = owner_program->expressions.size();
    clone.body = cloner.clone_expression(original.body);
    const auto cloned_expression_end = owner_program->expressions.size();
    cloner.populate_cloned_scopes();
    auto child_ancestry = ancestries[key_for(instantiation.function, instantiation.arguments)];
    child_ancestry.push_back({instantiation.function, instantiation.arguments});

    const auto declaration_id = owner_program->declarations.add(std::move(clone));
    if (auto *owner_module = std::get_if<hir::ModuleDeclaration>(&owner_program->declarations.get(owner))) owner_module->declarations.push_back(declaration_id);
    instantiation.specialized_symbol = new_symbol;
    instantiation.specialized_declaration = declaration_id;
    owner_program->specialization_debug_names[new_symbol] = debug_name;
    specialized.emplace(key_for(instantiation.function, instantiation.arguments), new_symbol);

    // Discover calls only after finishing all uses of the current vector
    // element: appending to the pending queue may reallocate that vector.
    collect_instantiations(*owner_program, program, cloned_expression_begin, cloned_expression_end, environment.types, child_ancestry, ancestries, owner_unit, environment);
  }

  // Rewrite generic calls in every compilation unit. A specialization can
  // be declared in one HIR while its call sites (including cloned recursive
  // calls) live in another. Rewriting only the HIR passed to run() leaves
  // those calls bound to the unspecialized generic symbol.
  for (const auto &unit : environment.units.all()) {
    if (!unit || !unit->hir) continue;
    auto &call_program = *unit->hir;
    const auto rewritten_count = call_program.expressions.size();

    for (std::size_t i = 0; i < rewritten_count; ++i) {
      auto &expression = call_program.expressions.get(hir::ExprId{static_cast<uint32_t>(i)});
      auto *call = std::get_if<hir::CallExpression>(&expression);
      if (!call || !call->callee.is_valid()) continue;

      const auto *application =
          std::get_if<hir::GenericApplicationExpression>(&call_program.expressions.get(call->callee));
      semantic::SymbolId function = semantic::SymbolId::invalid();
      std::vector<semantic::TypeId> arguments;

      if (application) {
        function = generic_callee(call_program, application->expression);
        for (const auto argument : application->arguments)
          arguments.push_back(type_of(call_program, argument));
      } else if (!call->inferred_generic_arguments.empty()) {
        function = call->symbol.is_valid() ? call->symbol : generic_callee(call_program, call->callee);
        arguments = call->inferred_generic_arguments;
      } else {
        continue;
      }

      if (!function.is_valid()) continue;
      const auto found = specialized.find(key_for(function, arguments));
      if (found != specialized.end()) call->symbol = found->second;
    }
  }
}

} // namespace celestia::monomorphization
