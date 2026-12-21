#include "celestia/frontend/ast/Node.hpp"


namespace celestia::ast {

enum class PrefixKind : uint8_t { Public, Private, Static, Extern, Export };

struct DeclarationPrefix : Node {
  PrefixKind kind;

  explicit DeclarationPrefix(PrefixKind kind) : Node(NodeKind::Prefix), kind(kind) {}
};

} // namespace celestia::ast
