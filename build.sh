
#!/bin/bash

set -e

# Garante a execução a partir do diretório raiz do projeto
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

export CC=clang
export CXX=clang++

# Opções
BUILD_TYPE="Debug"
BUILD_ONLY=false
ENABLE_ASAN=false
SAVE_LOGS=true
RUN_ARGS=()

for arg in "$@"; do
    case "$arg" in
        --asan)
            ENABLE_ASAN=true
            ;;
        --release)
            BUILD_TYPE="Release"
            ;;
        --build-only|-b)
            BUILD_ONLY=true
            ;;
        --no-log)
            SAVE_LOGS=false
            ;;
        *)
            RUN_ARGS+=("$arg")
            ;;
    esac
done

mkdir -p build/logs
cd build

# Identificação dos logs
TIMESTAMP="$(date '+%Y-%m-%d_%H-%M-%S')"
BUILD_LOG="logs/build_${TIMESTAMP}.log"
RUN_LOG="logs/run_${TIMESTAMP}.log"

# Flags
if [ "$BUILD_TYPE" = "Release" ]; then
    C_FLAGS="-O3 -DNDEBUG"
    CXX_FLAGS="-O3 -DNDEBUG -Wall -Wextra -Wno-unused-parameter -Wno-mismatched-tags"
else
    C_FLAGS="-O0 -g"
    CXX_FLAGS="-O0 -g -Wall -Wextra -Wno-unused-parameter -Wno-mismatched-tags"
fi

if [ "$ENABLE_ASAN" = true ] || [ "${ASAN:-0}" = "1" ]; then
    echo "==> AddressSanitizer & UndefinedBehaviorSanitizer ativados"
    C_FLAGS="$C_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer"
    CXX_FLAGS="$CXX_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer"
fi

# Detecta ccache
CMAKE_LAUNCHERS=()

if command -v ccache &>/dev/null; then
    CMAKE_LAUNCHERS=(
        -DCMAKE_C_COMPILER_LAUNCHER=ccache
        -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
    )
fi

# Configuração CMake
cmake -G Ninja \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_C_FLAGS="$C_FLAGS" \
    -DCMAKE_CXX_FLAGS="$CXX_FLAGS" \
    "${CMAKE_LAUNCHERS[@]}" \
    ..

# Número de threads
MAX_THREADS="${MAX_THREADS:-16}"
THREADS=$(nproc)

if [ "$THREADS" -gt "$MAX_THREADS" ]; then
    THREADS=$MAX_THREADS
fi

echo "==> Compilando com $THREADS threads"

# Build com log
if [ "$SAVE_LOGS" = true ]; then
    set -o pipefail
    ninja -j "$THREADS" 2>&1 | tee "$BUILD_LOG"
else
    ninja -j "$THREADS"
fi

if [ "$BUILD_ONLY" = true ]; then
    echo "==> Build concluído com sucesso!"
    exit 0
fi

# Executável padrão
if [ ${#RUN_ARGS[@]} -eq 0 ]; then
    RUN_ARGS=(
        run
        /home/wallison/Documentos/git/ayla/src/ayla/src/GenericFunctionTests.ayla
        --dump
        ast
    )
fi

echo "==> Executando Ayla"

# Execução com log
if [ "$SAVE_LOGS" = true ]; then
    set -o pipefail
    ./ayla "${RUN_ARGS[@]}" 2>&1 | tee "$RUN_LOG"
else
    ./ayla "${RUN_ARGS[@]}"
fi

echo ""
echo "==> Logs:"
echo "    Build: $BUILD_LOG"
echo "    Run:   $RUN_LOG"
