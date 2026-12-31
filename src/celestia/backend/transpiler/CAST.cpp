#include "CAST.hpp"
namespace celestia::codegen::c {
void Emitter::emit(const TranslationUnit &unit) const {
  for (const auto &include : unit.includes) output_ << "#include <" << include << ">\n";
  output_ << "\n";
  for (const auto &structure : unit.structures) emit_structure(structure);
  for (const auto &function : unit.prototypes) { emit_function(function); output_ << ";\n"; }
  if (!unit.prototypes.empty()) output_ << "\n";
}
void Emitter::emit_structure(const StructDeclaration &declaration) const {
  output_ << "typedef struct " << declaration.name << " " << declaration.name << ";\n";
  output_ << "struct " << declaration.name << " {\n";
  if (declaration.fields.empty()) output_ << "  unsigned char _empty;\n";
  for (const auto &field : declaration.fields) output_ << "  " << field.type << " " << field.name << ";\n";
  output_ << "};\n\n";
}
void Emitter::emit_function(const FunctionDeclaration &declaration) const {
  output_ << declaration.return_type << " " << declaration.name << "(";
  if (declaration.parameters.empty()) output_ << "void";
  else for (std::size_t i = 0; i < declaration.parameters.size(); ++i) {
    if (i) output_ << ", ";
    output_ << declaration.parameters[i].type << " " << declaration.parameters[i].name;
  }
  output_ << ")";
}
} // namespace celestia::codegen::c
