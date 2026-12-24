cmake_minimum_required(VERSION 3.28)

project(ayla LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(AYLA_APPLICATION_SOURCES
    src/ayla/AylaMain.cpp

    src/ayla/comand/CommandLine.cpp

    src/ayla/language/AylaLanguage.cpp
    src/ayla/language/Operators.cpp
    src/ayla/language/Tokens.cpp
)


set(AYLA_COMPILER_SOURCES
    src/celestia/compiler/CompilationRules.cpp
    src/celestia/compiler/Compiler.cpp
)

set(AYLA_LOWERING_SOURCES

    # Declarations
    src/celestia/middleend/lowering/declaration/LowerCapabilityDeclaration.cpp
    src/celestia/middleend/lowering/declaration/LowerStructDeclaration.cpp
    src/celestia/middleend/lowering/declaration/LowerVariableDeclaration.cpp

    # Expressions
    src/celestia/middleend/lowering/expression/LowerExpression.cpp
    src/celestia/middleend/lowering/expression/LowerLiteral.cpp

    # Patterns
    src/celestia/middleend/lowering/pattern/LowerPattern.cpp

    src/celestia/middleend/lowering/LowerigFunc.cpp
    # Types
    src/celestia/middleend/lowering/type/LowerType.cpp

    # Core
    src/celestia/middleend/lowering/LoweringDeclaration.cpp
)


set(AYLA_IR_SOURCES
    src/celestia/middleend/ir/IRDumper.cpp
)


set(AYLA_TRANSPILER_SOURCES
src/celestia/diagnostic/formatter/DiagnosticValueFormatter.cpp
    src/celestia/backend/transpiler/CGenerator.cpp
    src/celestia/backend/transpiler/declaration/CStructDeclarationGen.cpp
)


set(AYLA_INFRASTRUCTURE_SOURCES

    # Files
    src/celestia/file/FileDiscovery.cpp

    # Diagnostics
    src/celestia/diagnostic/text/LineCutter.cpp
    src/celestia/diagnostic/text/MarkerBuilder.cpp
)



add_library(ayla_core STATIC
    ${AYLA_APPLICATION_SOURCES}
    ${AYLA_COMPILER_SOURCES}
    ${AYLA_LOWERING_SOURCES}
    ${AYLA_IR_SOURCES}
    ${AYLA_TRANSPILER_SOURCES}
    ${AYLA_INFRASTRUCTURE_SOURCES}
)

add_subdirectory(src/celestia/frontend/semantic)
add_subdirectory(src/celestia/frontend/syntax)
add_subdirectory(src/debug)
# -------------------------------------------------------------
# Includes
# -------------------------------------------------------------

target_include_directories(ayla_core PUBLIC
    ${PROJECT_SOURCE_DIR}/src
)

add_executable(ayla main.cpp)
target_link_libraries(ayla PRIVATE ayla_core)

find_package(ICU REQUIRED COMPONENTS uc i18n)

target_link_libraries(ayla_core PUBLIC
    ICU::uc
    ICU::i18n
)


include(CTest)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(ayla_unit_tests
        tests/unit/semantic/TypeCheckerTests.cpp
    )

    target_link_libraries(ayla_unit_tests PRIVATE
        ayla_core
        GTest::gtest_main
    )

    include(GoogleTest)
    gtest_discover_tests(ayla_unit_tests)
endif()

# -------------------------------------------------------------
# Run
# -------------------------------------------------------------

add_custom_target(run
    COMMAND ayla
    DEPENDS ayla
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)