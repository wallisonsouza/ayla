target_sources(ayla_core PRIVATE

    # Collector
    ${CMAKE_CURRENT_LIST_DIR}/collector/SymbolCollector.cpp
    ${CMAKE_CURRENT_LIST_DIR}/collector/SymbolCollectorDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/collector/SymbolCollectorPattern.cpp


    # Resolver
    ${CMAKE_CURRENT_LIST_DIR}/resolver/Resolver.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverTypes.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverPatterns.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverExpressions.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverDeclarations.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverStatements.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverModule.cpp
    # Scope / Symbol
    ${CMAKE_CURRENT_LIST_DIR}/scope/ScopeLookup.cpp
    ${CMAKE_CURRENT_LIST_DIR}/symbol/SymbolTable.cpp

    # flow
    ${CMAKE_CURRENT_LIST_DIR}/flow/FlowAnalyzer.cpp

    # Type checker (HIR)
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeChecker.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerExpression.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerPatterns.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerCapability.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerImplementation.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerType.cpp
     ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerConstructors.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerGenerics.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerDiagnostic.cpp
)
