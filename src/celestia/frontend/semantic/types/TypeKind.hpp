#pragma once

namespace celestia::semantic {

enum class TypeKind {
    Unknown,
    Primitive,
    Never,
    Function,
    GenericDefinition,
    GenericInstance,
    Generic,
    Struct,
    Enum,
    Capability,
    Object,
 
};

}