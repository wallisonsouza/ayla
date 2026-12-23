
// #include "celestia/frontend/semantic/collector/SymbolCollector.hpp"

// void SymbolCollector::collect_declaration(hir::DeclId id) {
//   if (!id.is_valid()) return;

//   auto &declaration = hir.declarations.get(id);

//   std::visit(
//       [this](auto &node) {
//         using T = std::decay_t<decltype(node)>;

//         if constexpr (std::is_same_v<T, hir::ModuleDeclaration>)
//           collect_module(node);

//         else if constexpr (std::is_same_v<T, hir::FunctionDeclaration>)
//           collect_function(node);

//         else if constexpr (std::is_same_v<T, hir::StructDeclaration>)
//           collect_struct(node);

//         else if constexpr (std::is_same_v<T, hir::VariableDeclaration>)
//           collect_variable(node);

//         else if constexpr (std::is_same_v<T, hir::TypeDeclaration>)
//           collect_type(node);

//         else if constexpr (std::is_same_v<T, hir::CapabilityDeclaration>)
//           collect_capability(node);

//         else if constexpr (std::is_same_v<T, hir::ImplementationDeclaration>)
//           collect_implementation(node);

//         else if constexpr (std::is_same_v<T, hir::EnumDeclaration>)
//           collect_enum(node);
//       },
//       declaration);
// }