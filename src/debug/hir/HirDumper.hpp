#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/middleend/hir/HirProgram.hpp"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <ostream>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace celestia::debug {

// Prints the HIR after each semantic pass. IDs and resolved semantic fields
// are included so malformed lowering/resolution is visible in the tree.
class HirDumper {
public:
  explicit HirDumper(std::ostream &out = std::cout) : out_(out) {}

  void dump(CompilerEnvironment &env, const hir::HIR &program) {
    out_ << "HIR\n";
    for (auto module : program.root_modules) {
      dump_declaration(env, program, module, 1);
    }
    dump_instantiations(env, program);
  }

private:
  std::ostream &out_;

  void line(size_t depth, const std::string &value) {
    out_ << std::string(depth * 2, ' ') << value << '\n';
  }

  static std::string symbol(semantic::SymbolId id) {
    if (id.is_valid()) {
      return std::to_string(id.index());
    }
    return "invalid";
  }
  static std::string type(CompilerEnvironment &env, semantic::TypeId id) {
    if (!id.is_valid()) return "invalid";
    return std::to_string(id.index()) + ": " + env.types.get(id).to_string();
  }

  void dump_generic_parameters(CompilerEnvironment &env, const hir::HIR &p,
                               const std::vector<hir::GenericParameter> &parameters,
                               size_t d) {
    for (const auto &g : parameters) {
      line(d, "GenericParameter '" + g.name.text + "' [symbol=" + symbol(g.symbol) +
                  ", type=" + type(env, g.type) + "]");
      for (auto constraint : g.constraints) {
        line(d + 1, "Constraint:");
        dump_type(env, p, constraint, d + 2);
      }
    }
  }

  void dump_instantiations(CompilerEnvironment &env, const hir::HIR &p) {
    if (!p.generic_instantiations.empty()) {
      line(1, "GenericInstantiations");
      for (const auto &instantiation : p.generic_instantiations) {
        line(2, "Function [symbol=" + symbol(instantiation.function) + "]");
        for (auto argument : instantiation.arguments) {
          line(3, "TypeArgument: " + type(env, argument));
        }
      }
    }

    if (!p.specialization_debug_names.empty()) {
      std::vector<std::pair<semantic::SymbolId, std::string>> entries(
          p.specialization_debug_names.begin(), p.specialization_debug_names.end());
      std::sort(entries.begin(), entries.end(),
                [](const auto &left, const auto &right) {
                  return left.first.index() < right.first.index();
                });
      line(1, "SpecializationNames");
      for (const auto &[id, name] : entries) {
        line(2, symbol(id) + " -> " + name);
      }
    }
  }

  void dump_type(CompilerEnvironment &env, const hir::HIR &p, hir::TypeExprId id, size_t d) {
    if (!id.is_valid()) {
      line(d, "Type: <none>");
      return;
    }
    std::visit([&](const auto &n) {
      using T = std::decay_t<decltype(n)>;
      if constexpr (std::is_same_v<T, hir::NamedType>) {
        line(d, "NamedType '" + n.path.get_str() + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
      } else if constexpr (std::is_same_v<T, hir::GenericType>) {
        line(d, "GenericType '" + n.path.get_str() + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        for (auto a : n.arguments) {
          dump_type(env, p, a, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::ReferenceType>) {
        line(d, std::string(n.is_mutable ? "MutableReferenceType" : "ReferenceType") + " [type=" + type(env, n.type) + "]");
        dump_type(env, p, n.target, d + 1);
      } else {
        line(d, "FunctionType [type=" + type(env, n.type) + "]");
        for (auto a : n.parameters) {
          dump_type(env, p, a, d + 1);
        }
        dump_type(env, p, n.return_type, d + 1);
      }
    }, p.types.get(id));
  }

  void dump_pattern(CompilerEnvironment &env, const hir::HIR &p, hir::PatternId id, size_t d) {
    if (!id.is_valid()) {
      return;
    }
    std::visit([&](const auto &n) {
      using T = std::decay_t<decltype(n)>;
      if constexpr (std::is_same_v<T, hir::NamedPattern>) {
        line(d, "NamedPattern '" + n.name.text + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        dump_type(env, p, n.annotation, d + 1);
      } else if constexpr (std::is_same_v<T, hir::EnumVariantPattern>) {
        line(d, "EnumVariantPattern '" + n.path.get_str() + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        for (auto a : n.arguments) {
          dump_pattern(env, p, a, d + 1);
        }
      } else {
        line(d, "WildcardPattern");
      }
    }, p.patterns.get(id));
  }

  void dump_statement(CompilerEnvironment &env, const hir::HIR &p, hir::StmtId id, size_t d) {
    if (!id.is_valid()) {
      return;
    }
    std::visit([&](const auto &n) {
      using T = std::decay_t<decltype(n)>;
      if constexpr (std::is_same_v<T, hir::ExpressionStatement>) {
        line(d, "ExpressionStatement");
        dump_expression(env, p, n.expression, d + 1);
      } else if constexpr (std::is_same_v<T, hir::ReturnStatement>) {
        line(d, "ReturnStatement");
        dump_expression(env, p, n.value, d + 1);
      } else if constexpr (std::is_same_v<T, hir::BreakStatement>) {
        line(d, "BreakStatement");
      } else if constexpr (std::is_same_v<T, hir::ContinueStatement>) {
        line(d, "ContinueStatement");
      }
    }, p.statements.get(id));
  }

  void dump_expression(CompilerEnvironment &env, const hir::HIR &p, hir::ExprId id, size_t d) {
    if (!id.is_valid()) {
      line(d, "Expression: <none>");
      return;
    }
    std::visit([&](const auto &n) {
      using T = std::decay_t<decltype(n)>;
      if constexpr (std::is_same_v<T, hir::IdentifierExpression>) {
        line(d, "Identifier '" + n.path.get_str() + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
      } else if constexpr (std::is_same_v<T, hir::GenericApplicationExpression>) {
        line(d, "GenericApplication [type=" + type(env, n.type) + "]");
        line(d + 1, "Expression:");
        dump_expression(env, p, n.expression, d + 2);
        line(d + 1, "TypeArguments:");
        for (auto a : n.arguments) {
          dump_type(env, p, a, d + 2);
        }
      } else if constexpr (std::is_same_v<T, hir::CallExpression>) {
        line(d, "Call [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        line(d + 1, "Callee:");
        dump_expression(env, p, n.callee, d + 2);
        line(d + 1, "Arguments:");
        for (auto a : n.arguments) {
          dump_expression(env, p, a, d + 2);
        }
      } else if constexpr (std::is_same_v<T, hir::EnumVariantExpression>) {
        line(d, "EnumVariantExpression '" + n.name.text + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        for (auto a : n.arguments) {
          dump_expression(env, p, a, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::NumberLiteral>) {
        line(d, "Number '" + n.value + "' [type=" + type(env, n.type) + "]");
      } else if constexpr (std::is_same_v<T, hir::StringLiteral>) {
        line(d, "String '" + n.value + "' [type=" + type(env, n.type) + "]");
      } else if constexpr (std::is_same_v<T, hir::BooleanLiteral>) {
        line(d, std::string("Boolean ") + (n.value ? "true" : "false") + " [type=" + type(env, n.type) + "]");
      } else if constexpr (std::is_same_v<T, hir::NullLiteral>) {
        line(d, "Null [type=" + type(env, n.type) + "]");
      } else if constexpr (std::is_same_v<T, hir::BinaryExpression>) {
        line(d, "BinaryExpression [type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.lhs, d + 1);
        dump_expression(env, p, n.rhs, d + 1);
      } else if constexpr (std::is_same_v<T, hir::UnaryExpression>) {
        line(d, "UnaryExpression [type=" + type(env, n.type) + "]"); dump_expression(env, p, n.operand, d + 1);
      } else if constexpr (std::is_same_v<T, hir::AssignmentExpression>) {
        line(d, "Assignment [type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.target, d + 1);
        dump_expression(env, p, n.value, d + 1);
      } else if constexpr (std::is_same_v<T, hir::MemberAccessExpression>) {
        line(d, "MemberAccess '" + n.member.text + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.base, d + 1);
      } else if constexpr (std::is_same_v<T, hir::IndexAccessExpression>) {
        line(d, "IndexAccess [type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.base, d + 1);
        dump_expression(env, p, n.index, d + 1);
      } else if constexpr (std::is_same_v<T, hir::BlockExpression>) {
        line(d, "Block [scope=" + std::to_string(n.scope.index()) + ", type=" + type(env, n.type) + "]");
        for (const auto &item : n.items) std::visit([&](auto child) {
          using I = decltype(child);
          if constexpr (std::is_same_v<I, hir::DeclId>) dump_declaration(env, p, child, d + 1);
          else if constexpr (std::is_same_v<I, hir::StmtId>) dump_statement(env, p, child, d + 1);
          else dump_expression(env, p, child, d + 1);
        }, item.value);
        if (n.value.is_valid()) {
          line(d + 1, "Value:");
          dump_expression(env, p, n.value, d + 2);
        }
      } else if constexpr (std::is_same_v<T, hir::IfExpression>) {
        line(d, "IfExpression [type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.condition, d + 1);
        dump_expression(env, p, n.then_branch, d + 1);
        dump_expression(env, p, n.else_branch, d + 1);
      } else if constexpr (std::is_same_v<T, hir::WhileExpression>) {
        line(d, "WhileExpression [type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.condition, d + 1);
        dump_expression(env, p, n.body, d + 1);
      } else if constexpr (std::is_same_v<T, hir::ArrayLiteral>) {
        line(d, "ArrayLiteral [type=" + type(env, n.type) + "]");
        for (auto a : n.elements) {
          dump_expression(env, p, a, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::ObjectLiteral>) {
        line(d, "ObjectLiteral [type=" + type(env, n.type) + "]");
        for (const auto &f : n.fields) {
          dump_expression(env, p, f.value, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::StructLiteral>) {
        line(d, "StructLiteral [type=" + type(env, n.type) + "]");
        dump_type(env, p, n.type_expression, d + 1);
        for (const auto &f : n.fields) {
          line(d + 1, "Field '" + f.name.text + "'");
          dump_expression(env, p, f.value, d + 2);
        }
      } else if constexpr (std::is_same_v<T, hir::MatchExpression>) {
        line(d, "MatchExpression [type=" + type(env, n.type) + "]");
        dump_expression(env, p, n.value, d + 1);
        for (const auto &arm : n.arms) {
          dump_pattern(env, p, arm.pattern, d + 1);
          dump_expression(env, p, arm.body, d + 1);
        }
      }
    }, p.expressions.get(id));
  }

  void dump_declaration(CompilerEnvironment &env, const hir::HIR &p, hir::DeclId id, size_t d) {
    if (!id.is_valid()) {
      return;
    }
    std::visit([&](const auto &n) {
      using T = std::decay_t<decltype(n)>;
      if constexpr (std::is_same_v<T, hir::ModuleDeclaration>) {
        line(d, "Module '" + n.name.text + "' [module=" + std::to_string(n.module.index()) + ", scope=" + std::to_string(n.scope.index()) + "]");
        for (auto child : n.declarations) {
          dump_declaration(env, p, child, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>) {
        line(d, "Function '" + n.name.text + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + ", scope=" + std::to_string(n.scope.index()) + "]");
        dump_generic_parameters(env, p, n.generic_parameters, d + 1);
        for (auto a : n.parameters) {
          dump_pattern(env, p, a, d + 1);
        }
        if (n.return_type.is_valid()) {
          line(d + 1, "ReturnType:");
          dump_type(env, p, n.return_type, d + 2);
        }
        dump_expression(env, p, n.body, d + 1);
      } else if constexpr (std::is_same_v<T, hir::VariableDeclaration>) {
        line(d, "VariableDeclaration");
        dump_pattern(env, p, n.pattern, d + 1);
        dump_expression(env, p, n.initializer, d + 1);
      } else if constexpr (std::is_same_v<T, hir::StructDeclaration>) {
        line(d, "Struct '" + n.name.text + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        dump_generic_parameters(env, p, n.generic_parameters, d + 1);
        for (auto composition : n.compositions) {
          line(d + 1, "Composition:");
          dump_type(env, p, composition, d + 2);
        }
        for (const auto &f : n.fields) {
          line(d + 1, "Field '" + f.name.text + "' [symbol=" + symbol(f.symbol) +
                        ", type=" + type(env, f.type) + "]");
          dump_type(env, p, f.type_expression, d + 2);
        }
      } else if constexpr (std::is_same_v<T, hir::EnumDeclaration>) {
        line(d, "Enum '" + n.name.text + "' [symbol=" + symbol(n.symbol) + ", type=" + type(env, n.type) + "]");
        dump_generic_parameters(env, p, n.generic_parameters, d + 1);
        for (const auto &v : n.variants) {
          line(d + 1, "Variant '" + v.name.text + "' [symbol=" + symbol(v.symbol) +
                          ", type=" + type(env, v.type) + "]");
          for (auto payload : v.payload) {
            dump_type(env, p, payload, d + 2);
          }
        }
      } else if constexpr (std::is_same_v<T, hir::ModuleInitDeclaration>) {
        line(d, "ModuleInit");
        dump_expression(env, p, n.body, d + 1);
      } else if constexpr (std::is_same_v<T, hir::ImportDeclaration>) {
        std::string label = "Import '" + n.path.get_str() + "'";
        if (n.has_source_path) {
          label += " from '" + n.source_path + "'";
        }
        if (n.has_alias) {
          label += " as '" + n.alias + "'";
        }
        line(d, label);
      } else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>) {
        line(d, "Capability '" + n.name.text + "' [symbol=" + symbol(n.symbol) +
                    ", type=" + type(env, n.type) + ", scope=" + std::to_string(n.scope.index()) + "]");
        dump_generic_parameters(env, p, n.generic_parameters, d + 1);
        for (auto child : n.members) {
          dump_declaration(env, p, child, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>) {
        line(d, "Implementation [scope=" + std::to_string(n.scope.index()) + "]");
        dump_generic_parameters(env, p, n.generic_parameters, d + 1);
        line(d + 1, "Target:");
        dump_type(env, p, n.target, d + 2);
        line(d + 1, "Capability:");
        dump_type(env, p, n.capability, d + 2);
        for (auto child : n.members) {
          dump_declaration(env, p, child, d + 1);
        }
      } else if constexpr (std::is_same_v<T, hir::TypeDeclaration>) {
        line(d, "TypeDeclaration '" + n.name.text + "' [symbol=" + symbol(n.symbol) +
                    ", type=" + type(env, n.type) + ", scope=" + std::to_string(n.scope.index()) + "]");
        dump_generic_parameters(env, p, n.generic_parameters, d + 1);
      }
    }, p.declarations.get(id));
  }
};

} // namespace celestia::debug
