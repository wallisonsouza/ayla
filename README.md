# Ayla

Ayla is a small programming language and compiler written in C++23. The project is still under development, so the syntax and compiler behavior may change.

## A look at the syntax

A source file starts with its module name. Imports use the module path:

```ayla
module main

import math.vector
```

Declarations use a name followed by a colon. Functions use `fun`, parameters have explicit types, and the return type is written after `->`:

```ayla
sum: fun(a: Int, b: Int) -> Int {
    return a + b
}

main: fun() {
    let result = sum(10, 20)
}
```

A variable can have its type inferred from the initializer, or have its type written explicitly. Use `mut` for a mutable binding and `const` for a constant:

```ayla
let name = "Ayla"
let count: Int = 3
mut let score = 0
const answer = 42
```

Structs describe data, and values can be created with a struct literal:

```ayla
Player: struct {
    name: String
    health: Int
}

main: fun() {
    let player = Player {
        name: "Knight",
        health: 100
    }

    let current_health = player.health
}
```

Generic parameters belong to the declared type, after `fun`, `struct`, `enum`, `cap`, or `type`. Arrays can be inferred from their elements or annotated with `Array<T>`:

```ayla
identity: fun<T>(value: T) -> T {
    return value
}

Box: struct<T> {
    value: T
}

main: fun() {
    let numbers: Array<Int> = [10, 20, 30]
    let first = numbers[0]
}
```

The language also has enums, capabilities, and implementations:

```ayla
Direction: enum {
    North
    South
    East
    West
}

Named: cap {
    name: fun() -> String
}

impl Named Player {
    name: fun() -> String {
        return "Knight"
    }
}
```

Conditionals, loops, and common operators are available in expressions:

```ayla
clamp_health: fun(health: Int) -> Int {
    if health < 0 {
        return 0
    } else {
        if health > 100 {
            return 100
        }
    }

    return health
}
```

## Building

Ayla uses CMake and requires a C++23 compiler, CMake 3.28 or newer, ICU, and GoogleTest when building the tests.

```sh
cmake -S . -B build
cmake --build build -j
```

Run the test suite with:

```sh
ctest --test-dir build --output-on-failure
```

The command-line application currently provides `check`, `build`, and `run` commands. Use `--help` for the available options.

## Status

Ayla is an experimental language implementation. The parser, HIR and semantic analysis are being developed, and not every construct shown here is necessarily fully supported by every compiler stage yet.
