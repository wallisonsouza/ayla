#pragma once

namespace celestia::semantic {

enum class TypeKind {
    Unknown,
    Primitive,
    Never,
    Function,
    Reference,
    Reference,
    GenericDefinition,
    GenericInstance,
    Generic,
    Struct,
    Enum,
    Object,
 
};

}