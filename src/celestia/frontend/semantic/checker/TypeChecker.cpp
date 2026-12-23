#include "celestia/frontend/semantic/checker/TypeChecker.hpp"

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/frontend/semantic/module/Module.hpp"
#include "celestia/frontend/semantic/module/ModuleState.hpp"
#include "celestia/frontend/semantic/symbol/Symbol.hpp"
#include "celestia/frontend/semantic/types/type.hpp"
#include "debug/Trace.hpp"

#include <algorithm>
#include <type_traits>
#include <variant>

namespace celestia::semantic {

TypeChecker::TypeChecker(SemanticContext &context) : context(context), hir_(*context.unit.hir) {}

TypeId TypeChecker::current_function() const { return function_stack.empty() ? TypeId::invalid() : function_stack.back(); }

void TypeChecker::check_root() {
  debug::Trace::header(debug::Category::TypeChecker, "Starting type checking ({} root modules)", hir_.root_modules.size());
  for (const auto module : hir_.root_modules) {
    if (module.is_valid()) check_declaration(module);
  }
}

TypeId TypeChecker::check_declaration(hir::DeclId id) {
  if (!id.is_valid()) return TypeId::invalid();

  return std::visit(
      [this](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::ModuleDeclaration>) {
          debug::Trace::log(debug::Category::TypeChecker, "Checking module '{}'", node.name.text);
          return check_module(node);
        } else if constexpr (std::is_same_v<T, hir::VariableDeclaration>) {
          debug::Trace::log(debug::Category::TypeChecker, "Checking variable declaration");
          return check_variable(node);
        } else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
          return check_function(node);
        } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
          debug::Trace::header(debug::Category::TypeChecker, "Struct '{}'", node.name.text);
          return check_struct(node);
        } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
          debug::Trace::header(debug::Category::TypeChecker, "Enum '{}'", node.name.text);
          return check_enum(node);
        } else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>) {
          if (node.body.is_valid()) check_expression(node.body);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::ImportDeclaration>) {
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
          for (auto member : node.members) check_declaration(member);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
          resolve_type(node.target);
          resolve_type(node.capability);
          for (auto member : node.members) check_declaration(member);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
          if (node.symbol.is_valid() && !node.generic_parameters.empty()) {
            auto type = context.get_env().types.get_or_create_generic(node.symbol, node.generic_parameters.size());
            node.type = type;
            context.get_env().symbols.get(node.symbol).type = type;
          }
          return context.get_env().builtins.void_type;
        } else {
          return TypeId::invalid();
        }
      },
      hir_.declarations.get(id));
}

TypeId TypeChecker::check_module(hir::ModuleDeclaration &node) {
  debug::Trace::header(debug::Category::TypeChecker, "Module '{}': checking declarations", node.name.text);
  // Register nominal types before checking signatures so declarations can refer
  // to structs and enums declared later in the same module.
  for (auto declaration : node.declarations) {
    if (!declaration.is_valid()) continue;
    std::visit(
        [this](auto &decl) {
          using T = std::decay_t<decltype(decl)>;
          if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
            if (decl.symbol.is_valid()) {
              decl.type = context.get_env().types.get_or_create(decl.symbol, TypeKind::Struct);
              context.get_env().symbols.get(decl.symbol).type = decl.type;
            }
          } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
            if (decl.symbol.is_valid()) {
              decl.type = context.get_env().types.get_or_create(decl.symbol, TypeKind::Struct);
              context.get_env().symbols.get(decl.symbol).type = decl.type;
            }
          } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
            register_generic_parameters(decl.generic_parameters);
            if (decl.symbol.is_valid() && !decl.generic_parameters.empty()) {
              decl.type = context.get_env().types.get_or_create_generic(decl.symbol, decl.generic_parameters.size());
              context.get_env().symbols.get(decl.symbol).type = decl.type;
            }
          }
        },
        hir_.declarations.get(declaration));
  }
  // Function signatures are also available before checking any function body,
  // allowing calls to functions declared later in the module.
  for (auto declaration : node.declarations) {
    if (!declaration.is_valid()) continue;
    if (auto *function = std::get_if<hir::FunctionDeclaration>(&hir_.declarations.get(declaration))) make_function_type(*function);
  }
  for (auto declaration : node.declarations) check_declaration(declaration);
  if (node.module.is_valid()) context.get_env().modules.get(node.module).add_state(ModuleState::Checked);
  debug::Trace::log(debug::Category::TypeChecker, "Module '{}' type checking completed", node.name.text);
  return context.get_env().builtins.void_type;
}

TypeId TypeChecker::check_variable(hir::VariableDeclaration &node) {
  TypeId declared = check_pattern(node.pattern, ExpectedType::none());
  if (node.initializer.is_valid()) {
    ExpectedType expected = declared.is_valid() ? ExpectedType{declared, node.info.slice} : ExpectedType::none();
    TypeId actual = check_expression(node.initializer, expected);
    if (!actual.is_valid()) return TypeId::invalid();
    if (!declared.is_valid()) declared = actual;
  } else if (!declared.is_valid()) {
    report_cannot_infer(node.info.slice);
    return TypeId::invalid();
  }

  node.type = declared;
  if (node.symbol.is_valid()) context.get_env().symbols.get(node.symbol).type = declared;
  debug::Trace::log(debug::Category::TypeChecker, "Variable '{}' : {}", node.symbol.is_valid() ? context.get_env().symbols.get(node.symbol).name : "<pattern>", describe_type(declared));
  set_type(node.pattern, declared);
  return context.get_env().builtins.void_type;
}

void TypeChecker::register_generic_parameters(std::vector<hir::GenericParameter> &parameters) {
  for (auto &parameter : parameters) {
    if (!parameter.symbol.is_valid()) continue;
    parameter.type = context.get_env().types.get_or_create_generic(parameter.symbol, 0);
    context.get_env().symbols.get(parameter.symbol).type = parameter.type;
    for (auto constraint : parameter.constraints) resolve_type(constraint);
  }
}

TypeId TypeChecker::make_function_type(hir::FunctionDeclaration &node) {
  register_generic_parameters(node.generic_parameters);
  if (!node.symbol.is_valid()) {
    report_invalid_type(node.info.slice, "function declaration has no symbol");
    return TypeId::invalid();
  }

  auto type_id = context.get_env().types.get_or_create(node.symbol, TypeKind::Function);
  auto &base = context.get_env().types.get(type_id);
  if (base.kind != TypeKind::Function) {
    report_invalid_type(node.info.slice, "function symbol is associated with a non-function type");
    return TypeId::invalid();
  }

  auto &function = static_cast<FunctionType &>(base);
  function.params.clear();

  for (auto parameter : node.parameters) {
    TypeId parameter_type = check_pattern(parameter, ExpectedType::none());
    if (!parameter_type.is_valid()) {
      report_invalid_type(node.info.slice, "could not determine function parameter type");
      return TypeId::invalid();
    }
    function.params.push_back(parameter_type);
  }

  if (node.return_type.is_valid()) {
    function.return_type = resolve_type(node.return_type);
    if (!function.return_type.is_valid()) return TypeId::invalid();
    function.return_state = ReturnTypeState::Explicit;
  } else {
    function.return_type = TypeId::invalid();
    function.return_state = ReturnTypeState::Pending;
  }

  node.type = type_id;
  context.get_env().symbols.get(node.symbol).type = type_id;
  return type_id;
}

TypeId TypeChecker::check_function(hir::FunctionDeclaration &node) {
  debug::Trace::header(debug::Category::TypeChecker, "Function '{}'", node.name.text);
  TypeId function_id = make_function_type(node);
  if (!function_id.is_valid()) return TypeId::invalid();

  auto &function = static_cast<FunctionType &>(context.get_env().types.get(function_id));
  function_stack.push_back(function_id);

  if (node.body.is_valid()) check_expression(node.body);

  function_stack.pop_back();

  if (function.return_state == ReturnTypeState::Pending) {
    function.return_type = context.get_env().builtins.void_type;
    function.return_state = ReturnTypeState::Inferred;
  }

  debug::Trace::log(debug::Category::TypeChecker, "Function '{}' -> ({}) -> {}", node.name.text, function.params.size(), describe_type(function.return_type));
  return function_id;
}

TypeId TypeChecker::make_struct_type(hir::StructDeclaration &node) {
  register_generic_parameters(node.generic_parameters);
  if (!node.symbol.is_valid()) {
    report_invalid_type(node.info.slice, "struct declaration has no symbol");
    return TypeId::invalid();
  }

  TypeId type_id = context.get_env().types.get_or_create(node.symbol, TypeKind::Struct);
  auto &base = context.get_env().types.get(type_id);
  if (base.kind != TypeKind::Struct) return TypeId::invalid();

  node.type = type_id;
  context.get_env().symbols.get(node.symbol).type = type_id;
  auto &structure = static_cast<StructType &>(base);
  structure.members.clear();
  structure.member_lookup.clear();

  for (const auto &field : node.fields) {
    TypeId field_type = resolve_type(field.type_expression);
    if (!field_type.is_valid()) return TypeId::invalid();
    if (structure.has_member(field.name.text)) {
      report_invalid_type(field.info.slice, "duplicate struct field '" + field.name.text + "'");
      return TypeId::invalid();
    }
    structure.add_member(field.name.text, field_type);
    if (field.symbol.is_valid()) context.get_env().symbols.get(field.symbol).type = field_type;
  }

  for (auto composition_id : node.compositions) {
    TypeId composition = resolve_type(composition_id);
    if (!composition.is_valid()) return TypeId::invalid();
    const auto &composed = context.get_env().types.get(composition);
    if (composed.kind != TypeKind::Struct) {
      report_invalid_type(node.info.slice, "struct composition must refer to a struct type");
      return TypeId::invalid();
    }
    const auto &parent = static_cast<const StructType &>(composed);
    for (const auto &member : parent.members) {
      if (structure.has_member(member.name)) {
        report_invalid_type(node.info.slice, "duplicate field '" + member.name + "'");
        return TypeId::invalid();
      }
      structure.add_member(member.name, member.type);
    }
  }
  return type_id;
}

TypeId TypeChecker::check_struct(hir::StructDeclaration &node) { return make_struct_type(node); }

TypeId TypeChecker::check_enum(hir::EnumDeclaration &node) {
  register_generic_parameters(node.generic_parameters);
  if (!node.symbol.is_valid()) return TypeId::invalid();
  // Enums currently share the nominal struct representation until EnumType is introduced.
  TypeId type_id = context.get_env().types.get_or_create(node.symbol, TypeKind::Struct);
  node.type = type_id;
  context.get_env().symbols.get(node.symbol).type = type_id;
  for (auto &variant : node.variants) {
    for (auto payload : variant.payload) resolve_type(payload);
    if (variant.symbol.is_valid()) context.get_env().symbols.get(variant.symbol).type = type_id;
  }
  return type_id;
}

TypeId TypeChecker::resolve_type(hir::TypeExprId id) {
  if (!id.is_valid()) return TypeId::invalid();

  TypeId result = std::visit(
      [this](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NamedType>) {
          if (!node.symbol.is_valid()) {
            report_invalid_type(node.info.slice, "named type has not been resolved");
            return TypeId::invalid();
          }
          TypeId type = context.get_env().symbols.get(node.symbol).type;
          if (!type.is_valid()) report_invalid_type(node.info.slice, "symbol '" + node.name.text + "' is not a type");
          node.type = type;
          return type;
        } else if constexpr (std::is_same_v<T, hir::GenericType>) {
          if (!node.symbol.is_valid()) {
            report_invalid_type(node.info.slice, "generic type has not been resolved");
            return TypeId::invalid();
          }
          TypeId constructor = context.get_env().symbols.get(node.symbol).type;
          if (!constructor.is_valid()) {
            report_invalid_type(node.info.slice, "generic symbol '" + node.name.text + "' has no type");
            return TypeId::invalid();
          }
          const auto &base = context.get_env().types.get(constructor);
          if (base.kind != TypeKind::Generic) {
            report_invalid_type(node.info.slice, "type '" + node.name.text + "' is not generic");
            return TypeId::invalid();
          }
          const auto &generic = static_cast<const GenericDeclarationType &>(base);
          if (generic.arity != node.arguments.size()) {
            report_invalid_type(node.info.slice, "wrong number of generic type arguments");
            return TypeId::invalid();
          }
          std::vector<TypeId> arguments;
          for (auto argument : node.arguments) {
            TypeId type = resolve_type(argument);
            if (!type.is_valid()) return TypeId::invalid();
            arguments.push_back(type);
          }
          node.type = context.get_env().types.get_or_create_generic_instance(constructor, arguments);
          return node.type;
        } else if constexpr (std::is_same_v<T, hir::FunctionType>) {
          report_invalid_type(node.info.slice, "function type expressions are not yet supported by the type manager");
          return TypeId::invalid();
        }
        return TypeId::invalid();
      },
      hir_.types.get(id));
  if (result.is_valid()) debug::Trace::log(debug::Category::TypeChecker, "Resolved type -> {}", describe_type(result));
  return result;
}

TypeId TypeChecker::check_pattern(hir::PatternId id, ExpectedType expected) {
  if (!id.is_valid()) return TypeId::invalid();
  TypeId result = std::visit(
      [this, expected](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::NamedPattern>) {
          TypeId type = expected.type;
          if (node.annotation.is_valid()) {
            TypeId annotated = resolve_type(node.annotation);
            if (!annotated.is_valid()) return TypeId::invalid();
            if (type.is_valid() && !is_assignable(type, annotated)) {
              report_type_mismatch(node.info.slice, type, annotated, node.info.slice);
              return TypeId::invalid();
            }
            type = annotated;
          }
          if (!type.is_valid() && node.symbol.is_valid()) type = context.get_env().symbols.get(node.symbol).type;
          if (type.is_valid()) {
            node.type = type;
            if (node.symbol.is_valid()) context.get_env().symbols.get(node.symbol).type = type;
            debug::Trace::log(debug::Category::TypeChecker, "Binding '{}' -> {}", node.name.text, describe_type(type));
          } else {
            debug::Trace::log(debug::Category::TypeChecker, "Binding '{}' has no inferred type yet", node.name.text);
          }
          return type;
        } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
          if (!node.symbol.is_valid()) return TypeId::invalid();
          TypeId type = context.get_env().symbols.get(node.symbol).type;
          node.type = type;
          for (auto argument : node.arguments) check_pattern(argument, ExpectedType::none());
          return type;
        } else {
          return expected.type;
        }
      },
      hir_.patterns.get(id));
  if (result.is_valid()) debug::Trace::log(debug::Category::TypeChecker, "Pattern type -> {}", describe_type(result));
  return result;
}

TypeId TypeChecker::check_expression(hir::ExprId id, ExpectedType expected) {
  if (!id.is_valid()) return context.get_env().builtins.void_type;

  TypeId result = std::visit(
      [this, expected](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, hir::NumberLiteral>)
          return context.get_env().builtins.int_type;
        else if constexpr (std::is_same_v<T, hir::StringLiteral>)
          return context.get_env().builtins.string_type;
        else if constexpr (std::is_same_v<T, hir::BooleanLiteral>)
          return context.get_env().builtins.bool_type;
        else if constexpr (std::is_same_v<T, hir::NullLiteral>) {
          report_invalid_type(node.info.slice, "cannot infer the type of null without an expected type");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
          if (!node.symbol.is_valid()) {
            debug::Trace::log(debug::Category::TypeChecker, "Identifier '{}' has no resolved symbol", node.name.text);
            return TypeId::invalid();
          }
          TypeId type = context.get_env().symbols.get(node.symbol).type;
          debug::Trace::log(debug::Category::TypeChecker, "Identifier '{}' -> symbol {} : {}", node.name.text, node.symbol.index(), describe_type(type));
          return type;
        } else if constexpr (std::is_same_v<T, hir::BinaryExpression>)
          return check_binary(node);
        else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
          TypeId operand = check_expression(node.operand);
          if (!operand.is_valid()) return operand;
          if (node.operation == UnaryOperation::Not) {
            if (!is_same_type(operand, context.get_env().builtins.bool_type)) {
              report_type_mismatch(node.info.slice, context.get_env().builtins.bool_type, operand);
              return TypeId::invalid();
            }
            return context.get_env().builtins.bool_type;
          }
          return operand;
        } else if constexpr (std::is_same_v<T, hir::CallExpression>)
          return check_call(node);
        else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
          TypeId target = check_expression(node.target);
          TypeId value = check_expression(node.value, ExpectedType{target, node.info.slice});
          if (!target.is_valid() || !value.is_valid() || !is_assignable(target, value)) {
            if (target.is_valid() && value.is_valid()) report_type_mismatch(node.info.slice, target, value);
            return TypeId::invalid();
          }
          return target;
        } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
          TypeId base_type = check_expression(node.base);
          if (!base_type.is_valid()) return base_type;
          const auto &base = context.get_env().types.get(base_type);
          if (base.kind == TypeKind::Struct) {
            const auto &structure = static_cast<const StructType &>(base);
            TypeId member = structure.get_member(node.member.text);
            if (member.is_valid()) return member;
          } else if (base.kind == TypeKind::Object) {
            const auto &object = static_cast<const ObjectType &>(base);
            TypeId member = object.get_member(node.member.text);
            if (member.is_valid()) return member;
          }
          report_invalid_type(node.member.info.slice, "type has no member '" + node.member.text + "'");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
          TypeId base = check_expression(node.base);
          TypeId index = check_expression(node.index, ExpectedType{context.get_env().builtins.int_type, node.info.slice});
          if (!base.is_valid() || !index.is_valid()) return TypeId::invalid();
          const auto &type = context.get_env().types.get(base);
          if (type.kind == TypeKind::GenericInstance) {
            const auto &instance = static_cast<const GenericInstanceType &>(type);
            if (instance.constructor == context.get_env().constructors.array_constructor && instance.arguments.size() == 1) return instance.arguments.front();
          }
          report_invalid_type(node.info.slice, "indexed expression is not an array");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::IfExpression>)
          return check_if(node, expected);
        else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
          check_expression(node.condition, ExpectedType{context.get_env().builtins.bool_type, node.info.slice});
          check_expression(node.body);
          return context.get_env().builtins.void_type;
        } else if constexpr (std::is_same_v<T, hir::BlockExpression>)
          return check_block(node, expected);
        else if constexpr (std::is_same_v<T, hir::ArrayLiteral>)
          return check_array(node, expected);
        else if constexpr (std::is_same_v<T, hir::StructLiteral>)
          return check_struct_literal(node, expected);
        else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
          for (const auto &field : node.fields) check_expression(field.value);
          report_invalid_type(node.info.slice, "object literal type inference is not implemented");
          return TypeId::invalid();
        } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
          TypeId value = check_expression(node.value);
          TypeId common = TypeId::invalid();
          for (auto &arm : node.arms) {
            check_pattern(arm.pattern, ExpectedType::none());
            TypeId arm_type = check_expression(arm.body, expected);
            if (!arm_type.is_valid()) return TypeId::invalid();
            common = common.is_valid() ? (is_assignable(common, arm_type) ? common : arm_type) : arm_type;
          }
          (void)value;
          return common;
        }
        return TypeId::invalid();
      },
      hir_.expressions.get(id));

  if (result.is_valid()) {
    set_type(id, result);
    TypeId checked = check_expected(result, expected, std::visit([](const auto &node) { return node.info.slice; }, hir_.expressions.get(id)));
    if (checked.is_valid()) debug::Trace::log(debug::Category::TypeChecker, "Expression inferred as {}", describe_type(checked));
    return checked;
  }
  debug::Trace::log(debug::Category::TypeChecker, "Expression type could not be determined");
  return result;
}

TypeId TypeChecker::check_binary(hir::BinaryExpression &node) {
  TypeId lhs = check_expression(node.lhs);
  TypeId rhs = check_expression(node.rhs);
  if (!lhs.is_valid() || !rhs.is_valid()) return TypeId::invalid();
  debug::Trace::log(debug::Category::TypeChecker, "Binary '{}' : {} and {}", binary_operation_string(node.operation), describe_type(lhs), describe_type(rhs));
  TypeId result = binary_result_type(node.operation, lhs, rhs);
  if (!result.is_valid()) {
    report_invalid_type(node.info.slice, "invalid operands for binary operator '" + std::string(binary_operation_string(node.operation)) + "'");
  } else {
    debug::Trace::log(debug::Category::TypeChecker, "Binary result -> {}", describe_type(result));
  }
  return result;
}

TypeId TypeChecker::check_call(hir::CallExpression &node) {
  debug::Trace::log(debug::Category::TypeChecker, "Checking call with {} arguments", node.arguments.size());
  TypeId callee = check_expression(node.callee);
  if (!callee.is_valid()) return TypeId::invalid();
  const auto &base = context.get_env().types.get(callee);
  if (base.kind != TypeKind::Function) {
    report_invalid_type(node.info.slice, "called expression is not a function");
    return TypeId::invalid();
  }
  const auto &function = static_cast<const FunctionType &>(base);
  if (function.params.size() != node.arguments.size()) {
    report_invalid_type(node.info.slice, "wrong number of function arguments");
    return TypeId::invalid();
  }
  for (size_t i = 0; i < node.arguments.size(); ++i) {
    debug::Trace::log(debug::Category::TypeChecker, "Argument {} expects {}", i, describe_type(function.params[i]));
    TypeId actual = check_expression(node.arguments[i], ExpectedType{function.params[i], node.info.slice});
    if (!actual.is_valid() || !is_assignable(function.params[i], actual)) return TypeId::invalid();
  }
  debug::Trace::log(debug::Category::TypeChecker, "Call result -> {}", describe_type(function.return_type));
  return function.return_type;
}

TypeId TypeChecker::check_if(hir::IfExpression &node, ExpectedType expected) {
  TypeId condition = check_expression(node.condition, ExpectedType{context.get_env().builtins.bool_type, node.info.slice});
  if (!condition.is_valid()) return TypeId::invalid();
  TypeId then_type = check_expression(node.then_branch, expected);
  if (!then_type.is_valid()) return TypeId::invalid();
  if (!node.else_branch.is_valid()) {
    if (!is_same_type(then_type, context.get_env().builtins.void_type)) {
      report_type_mismatch(node.info.slice, context.get_env().builtins.void_type, then_type);
      return TypeId::invalid();
    }
    return context.get_env().builtins.void_type;
  }
  TypeId else_type = check_expression(node.else_branch, expected);
  if (!else_type.is_valid()) return TypeId::invalid();
  if (expected.is_valid()) return expected.type;
  if (is_assignable(then_type, else_type)) return then_type;
  if (is_assignable(else_type, then_type)) return else_type;
  report_type_mismatch(node.info.slice, then_type, else_type, node.info.slice);
  return TypeId::invalid();
}

TypeId TypeChecker::check_block(hir::BlockExpression &node, ExpectedType expected) {
  for (const auto &item : node.items) {
    std::visit(
        [this](auto id) {
          using T = decltype(id);
          if constexpr (std::is_same_v<T, hir::DeclId>)
            check_declaration(id);
          else if constexpr (std::is_same_v<T, hir::StmtId>)
            check_statement(id);
          else if constexpr (std::is_same_v<T, hir::ExprId>)
            check_expression(id);
        },
        item.value);
  }
  TypeId result = node.value.is_valid() ? check_expression(node.value, expected) : context.get_env().builtins.void_type;
  node.type = result;
  return result;
}

TypeId TypeChecker::check_array(hir::ArrayLiteral &node, ExpectedType expected) {
  TypeId element_type = TypeId::invalid();
  if (expected.is_valid()) {
    const auto &base = context.get_env().types.get(expected.type);
    if (base.kind == TypeKind::GenericInstance) {
      const auto &instance = static_cast<const GenericInstanceType &>(base);
      if (instance.constructor == context.get_env().constructors.array_constructor && instance.arguments.size() == 1) element_type = instance.arguments.front();
    }
  }
  for (auto element : node.elements) {
    TypeId actual = check_expression(element, element_type.is_valid() ? ExpectedType{element_type, node.info.slice} : ExpectedType::none());
    if (!actual.is_valid()) return TypeId::invalid();
    if (!element_type.is_valid())
      element_type = actual;
    else if (!is_assignable(element_type, actual)) {
      report_type_mismatch(node.info.slice, element_type, actual);
      return TypeId::invalid();
    }
  }
  if (!element_type.is_valid()) {
    report_cannot_infer(node.info.slice);
    return TypeId::invalid();
  }
  if (expected.is_valid()) return expected.type;
  return context.get_env().types.get_or_create_generic_instance(context.get_env().constructors.array_constructor, {element_type});
}

TypeId TypeChecker::check_struct_literal(hir::StructLiteral &node, ExpectedType expected) {
  TypeId structure_type = expected.is_valid() ? expected.type : resolve_type(node.type_expression);
  if (!structure_type.is_valid()) return TypeId::invalid();
  const auto &base = context.get_env().types.get(structure_type);
  if (base.kind != TypeKind::Struct) {
    report_invalid_type(node.info.slice, "struct literal requires a struct type");
    return TypeId::invalid();
  }
  const auto &structure = static_cast<const StructType &>(base);
  for (const auto &field : node.fields) {
    TypeId field_type = structure.get_member(field.name.text);
    if (!field_type.is_valid()) {
      report_invalid_type(field.info.slice, "struct has no field '" + field.name.text + "'");
      return TypeId::invalid();
    }
    TypeId actual = check_expression(field.value, ExpectedType{field_type, field.info.slice});
    if (!actual.is_valid() || !is_assignable(field_type, actual)) return TypeId::invalid();
  }
  return structure_type;
}

TypeId TypeChecker::check_statement(hir::StmtId id) {
  if (!id.is_valid()) return TypeId::invalid();
  return std::visit(
      [this](auto &node) -> TypeId {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, hir::ExpressionStatement>)
          return check_expression(node.expression);
        else if constexpr (std::is_same_v<T, hir::ReturnStatement>)
          return check_return(node);
        return TypeId::invalid();
      },
      hir_.statements.get(id));
}

TypeId TypeChecker::check_return(hir::ReturnStatement &node) {
  TypeId function_id = current_function();
  if (!function_id.is_valid()) {
    report_invalid_type(node.info.slice, "return outside function");
    return TypeId::invalid();
  }
  auto &function = static_cast<FunctionType &>(context.get_env().types.get(function_id));
  TypeId actual = node.value.is_valid() ? check_expression(node.value) : context.get_env().builtins.void_type;
  if (!actual.is_valid()) return TypeId::invalid();
  if (function.return_state == ReturnTypeState::Pending) {
    function.return_type = actual;
    function.return_state = ReturnTypeState::Inferred;
  } else if (!is_assignable(function.return_type, actual)) {
    report_type_mismatch(node.info.slice, function.return_type, actual);
    return TypeId::invalid();
  }
  return context.get_env().builtins.never_type;
}

TypeId TypeChecker::check_expected(TypeId actual, ExpectedType expected, SourceSlice actual_slice) {
  if (!expected.is_valid() || is_assignable(expected.type, actual)) return actual;
  report_type_mismatch(actual_slice, expected.type, actual, expected.slice);
  return TypeId::invalid();
}

bool TypeChecker::is_same_type(TypeId lhs, TypeId rhs) const { return lhs.is_valid() && rhs.is_valid() && lhs == rhs; }

bool TypeChecker::is_assignable(TypeId target, TypeId source) const {
  if (!target.is_valid() || !source.is_valid()) return false;
  if (target == source) return true;
  const auto &target_type = context.get_env().types.get(target);
  const auto &source_type = context.get_env().types.get(source);
  if (target_type.kind == TypeKind::GenericInstance && source_type.kind == TypeKind::GenericInstance) {
    const auto &t = static_cast<const GenericInstanceType &>(target_type);
    const auto &s = static_cast<const GenericInstanceType &>(source_type);
    if (t.constructor != s.constructor || t.arguments.size() != s.arguments.size()) return false;
    for (size_t i = 0; i < t.arguments.size(); ++i)
      if (!is_assignable(t.arguments[i], s.arguments[i])) return false;
    return true;
  }
  return false;
}

TypeId TypeChecker::binary_result_type(BinaryOperation operation, TypeId lhs, TypeId rhs) const {
  if (!lhs.is_valid() || !rhs.is_valid()) return TypeId::invalid();
  const auto bool_type = context.get_env().builtins.bool_type;
  switch (operation) {
  case BinaryOperation::Add:
  case BinaryOperation::Subtract:
  case BinaryOperation::Multiply:
  case BinaryOperation::Divide:
  case BinaryOperation::Modulo: return is_same_type(lhs, rhs) ? lhs : TypeId::invalid();
  case BinaryOperation::And:
  case BinaryOperation::Or: return is_same_type(lhs, bool_type) && is_same_type(rhs, bool_type) ? bool_type : TypeId::invalid();
  case BinaryOperation::Equal:
  case BinaryOperation::NotEqual:
  case BinaryOperation::Less:
  case BinaryOperation::LessEqual:
  case BinaryOperation::Greater:
  case BinaryOperation::GreaterEqual: return is_same_type(lhs, rhs) ? bool_type : TypeId::invalid();
  case BinaryOperation::Assign: return is_assignable(lhs, rhs) ? lhs : TypeId::invalid();
  }
  return TypeId::invalid();
}

void TypeChecker::set_type(hir::ExprId id, TypeId type) {
  if (!id.is_valid()) return;
  std::visit([type](auto &node) { node.type = type; }, hir_.expressions.get(id));
}
void TypeChecker::set_type(hir::PatternId id, TypeId type) {
  if (!id.is_valid()) return;
  std::visit(
      [type](auto &node) {
        if constexpr (requires { node.type = type; }) node.type = type;
      },
      hir_.patterns.get(id));
}
void TypeChecker::set_type(hir::TypeExprId id, TypeId type) {
  if (!id.is_valid()) return;
  std::visit(
      [type](auto &node) {
        if constexpr (requires { node.type = type; }) node.type = type;
      },
      hir_.types.get(id));
}

void TypeChecker::report_type_mismatch(SourceSlice actual_slice, TypeId expected, TypeId actual, SourceSlice expected_slice) {
  debug::Trace::log(debug::Category::TypeChecker, "Type mismatch: expected {}, found {}", describe_type(expected), describe_type(actual));
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::TypeMismatch,
      .primary_slice = actual_slice,
      .arguments = {},
      .labels =
          {
              diagnostic::label(expected_slice, diagnostic::LabelCode::ExpectedType, {expected}),
              diagnostic::label(actual_slice, diagnostic::LabelCode::FoundType, {actual}),
          },
  });
}
void TypeChecker::report_invalid_type(SourceSlice slice, std::string message) {
  debug::Trace::log(debug::Category::TypeChecker, "Type error: {}", message);
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::InvalidType,
      .primary_slice = slice,
      .arguments = {std::move(message)},
      .labels = {diagnostic::label(slice, diagnostic::LabelCode::Location)},
  });
}
void TypeChecker::report_cannot_infer(SourceSlice slice) {
  debug::Trace::log(debug::Category::TypeChecker, "Cannot infer type at source location");
  context.unit.diagnostics.report({
      .severity = diagnostic::Severity::Error,
      .code = diagnostic::DiagnosticCode::CannotInferType,
      .primary_slice = slice,
      .arguments = {},
      .labels = {diagnostic::label(slice, diagnostic::LabelCode::Location)},
  });
}

std::string TypeChecker::describe_type(TypeId id) const {
  if (!id.is_valid()) return "Invalid";
  const auto &type = context.get_env().types.get(id);
  if (type.kind == TypeKind::Primitive || type.kind == TypeKind::Never) return type.to_string();
  if (type.kind == TypeKind::Struct) {
    const auto &structure = static_cast<const StructType &>(type);
    return context.get_env().symbols.get(structure.symbol).name;
  }
  if (type.kind == TypeKind::Function) return "Function";
  if (type.kind == TypeKind::Generic) {
    const auto &generic = static_cast<const GenericDeclarationType &>(type);
    return context.get_env().symbols.get(generic.symbol).name;
  }
  if (type.kind == TypeKind::GenericInstance) {
    const auto &instance = static_cast<const GenericInstanceType &>(type);
    std::string result = describe_type(instance.constructor) + "<";
    for (size_t i = 0; i < instance.arguments.size(); ++i) {
      if (i) result += ", ";
      result += describe_type(instance.arguments[i]);
    }
    return result + ">";
  }
  return type.to_string();
}

} // namespace celestia::semantic
