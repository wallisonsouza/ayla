#pragma once

#include <string>
#include <vector>
#include <ostream>

namespace celestia::codegen::c {

struct Field {
  std::string type;
  std::string name;
};

struct StructDeclaration {
  std::string name;
  std::vector<Field> fields;
};

struct Parameter {
  std::string type;
  std::string name;
};

struct FunctionDeclaration {
  std::string return_type;
  std::string name;
  std::vector<Parameter> parameters;
};

struct TranslationUnit {
  std::vector<std::string> includes;
  std::vector<StructDeclaration> structures;
  std::vector<FunctionDeclaration> prototypes;
};

class Emitter {
public:
  explicit Emitter(std::ostream &output) : output_(output) {}
  void emit(const TranslationUnit &unit) const;

private:
  std::ostream &output_;
  void emit_structure(const StructDeclaration &declaration) const;
  void emit_function(const FunctionDeclaration &declaration) const;
};

} // namespace celestia::codegen::c
