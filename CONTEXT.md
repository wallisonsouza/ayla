# Ayla — Contexto de desenvolvimento

> Documento curto de continuidade. Leia antes de alterar o compilador e atualize somente quando uma mudança relevante for concluída. Não substitui o código: confirme sempre a implementação atual na branch.

## Projeto e estado

- Repositório: https://github.com/wallisonsouza/ayla
- Branch de trabalho: `feature/hir-semantic-pipeline`
- Último commit analisado: `e0d05dac1255a787d76ab3c1b55887fb1bb2bff6` (migração dos parâmetros genéricos para o tipo declarado).
- Ayla é uma linguagem experimental inspirada em C, compilador em C++23.
- Build: CMake (>= 3.28), ICU e GoogleTest para testes; executar testes com `ctest --test-dir build --output-on-failure`.

## Arquitetura atual

Pipeline normal em `src/celestia/compiler/CompilationRules.cpp`:

`Lex -> Parser -> HIRBuild -> SymbolCollector -> Resolver -> Check -> Lowering -> Transpile`.

- AST: `src/celestia/frontend/ast`.
- HIR: `src/celestia/middleend/hir`; `HIR` possui arenas separadas para expressions, statements, declarations, patterns e type expressions.
- Construção da HIR: `HirBuilder.hpp`; não deve reter ponteiros para AST.
- Símbolos/escopos: `frontend/semantic/collector`.
- Resolução de nomes e tipos: `frontend/semantic/resolver`.
- Verificação: `frontend/semantic/checker/TypeChecker.hpp`, dividido em arquivos `TypeChecker*.cpp`.
- Diagnósticos são acumulados em `CompilationUnit::diagnostics` via `DiagnosticContext::report()`; `all()` retorna o vetor completo.
- `CheckStage::run()` cria `SemanticContext` e executa `TypeChecker::check_root()`.

## Sintaxe de parâmetros genéricos (2026-12-27)

A sintaxe de declaração foi alterada para manter os nomes name-first e colocar os parâmetros genéricos depois da keyword de tipo:

- Função: `identity: fun<T>(value: T) -> T { ... }`
- Struct: `Box: struct<T> { value: T }`
- Enum/capability/type seguem o mesmo padrão: `Name: enum<T>`, `Name: cap<T>`, `Name: type<T>`.
- Métodos em `impl` e membros de `cap` usam generics depois de `fun`.
- Parâmetros genéricos agora são campos próprios nas declarações AST; HIR continua armazenando `generic_parameters`, sem depender de `GenericName`.
- A aplicação explícita continua igual: `identity<String>(value)` e `Array<Int>`.
- O sincronizador do parser reconhece declarações name-first por `IDENTIFIER COLON`, sem precisar olhar dentro de `<...>`.

A sintaxe antiga `identity<T>: fun` não é mais aceita. Build e testes ainda precisam ser executados localmente após sincronizar a branch.

## Semântica de genéricos observada

- Declarações usam sintaxe como `identity: fun<T>(value: T) -> T { ... }`.
- Aplicação explícita: `identity<String>(value)`; a HIR usa `GenericApplicationExpression` envolvendo a expressão chamada.
- `ResolverExpressions.cpp` resolve a expressão-base e os argumentos de tipo da aplicação genérica.
- `TypeCheckerExpression.cpp`: `check_generic_application()` resolve argumentos explícitos e substitui os tipos dos parâmetros/retorno, criando um tipo de função especializado.
- `check_call()` também contém inferência de argumentos genéricos para chamadas sem aplicação explícita.
- Não especializar/mutar o tipo genérico original da declaração; especialização deve pertencer à chamada.

## Investigação em andamento: somente o primeiro erro é exibido

Reprodução reportada: várias funções independentes chamam funções genéricas com argumentos incompatíveis, mas a CLI mostra apenas o primeiro diagnóstico.

Fatos confirmados no commit analisado:

- `TypeChecker::check_root()` percorre todos os módulos-raiz.
- `TypeChecker::check_module()` faz uma passagem para registrar tipos nominais, outra para preparar assinaturas de funções e depois percorre todas as declarações com `check_declaration()`. O retorno inválido de uma declaração não interrompe explicitamente esse laço.
- `TypeChecker::check_block()` também percorre todos os itens do bloco e ignora o retorno de cada declaração/statement/expressão.
- `check_function()` verifica o corpo e depois desempilha a função; não interrompe o módulo por um erro no corpo.
- `DiagnosticContext::report()` simplesmente faz `push_back`; não limita a um diagnóstico.
- `AylaMain.cpp` imprime todos os itens de `unit->diagnostics.all()`.

Conclusão: a hipótese simples de que o laço de declarações do TypeChecker para no primeiro erro não é sustentada pelo código. A causa ainda não foi isolada. Não fazer alteração especulativa.

Próximos passos recomendados:
1. Executar a reprodução no commit atual e conferir o dump da HIR: quantidade e nomes das declarações/funções de teste.
2. Adicionar temporariamente traces no início/fim de `check_module`, `check_declaration` e `check_function`, incluindo nome da função e quantidade de diagnósticos.
3. Confirmar se os casos seguintes chegam ao TypeChecker; separar falha de parsing/HIR/resolução de falha de verificação.
4. Se todos chegam ao checker, acompanhar o vetor de diagnósticos antes e depois de cada declaração e conferir a apresentação da CLI.
5. Criar um teste unitário em `tests/unit/semantic/TypeCheckerTests.cpp` que exija múltiplos diagnósticos numa única compilação.

Arquivos úteis:
- `src/Tests.ayla`: reprodução manual atual de chamadas genéricas inválidas.
- `tests/typechecker.ayla`: suíte manual de regressão do TypeChecker.
- `tests/unit/semantic/TypeCheckerTests.cpp`: testes automatizados existentes.
- `src/celestia/frontend/syntax/parser/Parser.cpp`: parsing do módulo; observar que o parser também pode criar módulo implícito quando não há declaração `module`.

## Preferências de trabalho

- Priorizar correções pequenas e diretas, sem abstrações desnecessárias.
- Ao implementar, adaptar ao desenho e convenções já existentes no repositório.
- Validar com build e testes relevantes; não afirmar que compilou/testou se isso não foi executado.
- Após cada mudança estrutural concluída, atualizar este arquivo com o novo estado e remover notas já resolvidas.
- Em novas sessões, ler este arquivo e conferir o estado real da branch antes de continuar.

## Parser: recuperação de erros em blocos e módulos (2026-12-25)

Alterações feitas na branch `feature/hir-semantic-pipeline`:

- `Parser::parse_block_items()` agora tenta recuperar erros locais em vez de abortar o bloco no primeiro statement inválido.
- Erros retornados por `parse_declaration()` não são tratados como `NoMatch`: o parser recupera e continua, sem tentar reinterpretar a mesma construção como statement/expressão.
- Falhas sem alternativa reconhecida emitem diagnóstico `Unexpected`; ausência do separador de linha emite `Expected NEW_LINE`.
- `synchronize_block_item()` preserva `CLOSE_BRACE`, `UNDERSCORE` e o início de uma declaração seguinte; reconhece delimitadores aninhados e sincroniza no próximo `NEW_LINE`.
- `is_declaration_start()` também reconhece `LET_KEYWORD` e `CONST_KEYWORD`.
- `parse_function_declaration()` propaga falhas sem chamar `synchronize_declaration()`; a recuperação deve ser feita pelo contexto chamador.
- `parse_module_body()` agora tenta sincronizar após declarações inválidas em vez de encerrar o parsing do módulo.

Arquivos alterados:
- `src/celestia/frontend/syntax/parser/Parser.hpp`
- `src/celestia/frontend/syntax/parser/ParserExpression.cpp`
- `src/celestia/frontend/syntax/parser/Parser.cpp`

Observação: `ParserFunction.cpp` já estava sem sincronização interna quando foi verificado novamente; a implementação atual propaga os erros. Build e testes automatizados ainda precisam ser executados localmente. A recuperação estrutural de blocos com delimitadores ausentes ainda merece testes específicos, especialmente com blocos aninhados.

## Parser: Match para expressões e statements (2026-12-25)

Na branch `feature/hir-semantic-pipeline`, os pontos de entrada agora usam os três estados de `Match<T*>`:

- `Parser::parse_expression()` retorna `Match<ast::Expression*>`.
  - `NoMatch` quando nenhum token foi consumido e não havia expressão iniciando.
  - `Error` quando o parser consumiu tokens e não conseguiu completar a expressão.
  - `Success` com a expressão construída.
- `Parser::parse_statement()` retorna `Match<ast::Statement*>`; atualmente `return` é o statement reconhecido. Outras construções retornam `NoMatch`.
- `BlockItems` tenta statement somente após declaração retornar `NoMatch`; tenta expressão somente após statement retornar `NoMatch`. Erros são encaminhados à recuperação.
- Atualizados os consumidores de `parse_expression()` em ParserExpression.cpp, ParserStatement.cpp, ParserLiteral.cpp, ParserDeclaration.cpp e Parser.cpp.

Limitação atual: os parsers internos/auxiliares de expressão (primary, postfix, unary, binary, call, index, if, match, while, block etc.) ainda retornam ponteiros e propagam falha via `nullptr`. O novo `parse_expression()` classifica o resultado usando se o cursor avançou. Isso estabelece a API de três estados na fronteira usada pelos chamadores, mas não substitui uma conversão completa de cada parser interno para `Match`. Essa conversão pode ser feita incrementalmente para propagar erros sem heurística de posição.

Build e testes ainda não foram executados; validar localmente após sincronizar a branch.


## Análise de fluxo no TypeChecker (2026-12-26)

- FlowResult é calculado recursivamente pelo TypeChecker, sem armazenar estado nos nós HIR.
- A análise diferencia caminhos que continuam, retornam e divergem.
- Blocos, return, if/else, while, match (conservadoramente) e expressões never são considerados.
- Retorno não-void ausente gera erro MissingReturn; código após término de fluxo gera warning UnreachableCode.
- Sem break/continue no HIR, while true é considerado divergente quando o corpo não tem caminho de saída normal.
- Foram adicionados testes para retorno ausente, retorno nos dois ramos e código inalcançável.
- Build e testes ainda precisam ser executados localmente.
