target_sources(ayla_core PRIVATE

    # Collector
    ${CMAKE_CURRENT_LIST_DIR}/collector/SymbolCollector.cpp
    ${CMAKE_CURRENT_LIST_DIR}/collector/SymbolCollectorDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/collector/SymbolCollectorPattern.cpp


    # Resolver
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolveModuleDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/Resolver.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverExpression.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverGeneric.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverLiteral.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverName.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverPattern.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolverType.cpp
    ${CMAKE_CURRENT_LIST_DIR}/resolver/ResolveStatement.cpp

    # Scope / Symbol
    ${CMAKE_CURRENT_LIST_DIR}/scope/ScopeLookup.cpp
    ${CMAKE_CURRENT_LIST_DIR}/symbol/SymbolTable.cpp

    # Module
    ${CMAKE_CURRENT_LIST_DIR}/module/ModuleLookup.cpp

    # Type checker (HIR)
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeChecker.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerDeclaration.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerExpression.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerType.cpp
    ${CMAKE_CURRENT_LIST_DIR}/checker/TypeCheckerDiagnostic.cpp
)
