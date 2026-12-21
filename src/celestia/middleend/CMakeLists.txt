target_sources(ayla PRIVATE
    # Lowering
    ${CMAKE_CURRENT_LIST_DIR}/lowering/LoweringDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/declaration/LowerCapabilityDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/declaration/LowerDeclarations.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/declaration/LowerStructDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/declaration/LowerVariableDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/expression/LowerExpression.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/expression/LowerLiteral.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/pattern/LowerPattern.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lowering/type/LowerType.cpp

    # IR
    ${CMAKE_CURRENT_LIST_DIR}/ir/IRDumper.cpp
)
