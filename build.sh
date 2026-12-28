#!/bin/bash

set -euo pipefail

# ============================================================
# Diretórios
# ============================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

cd "$SCRIPT_DIR"

# ============================================================
# Compiladores
# ============================================================

CC_COMPILER="/usr/bin/clang"
CXX_COMPILER="/usr/bin/clang++"

if [[ ! -x "$CC_COMPILER" || ! -x "$CXX_COMPILER" ]]; then
    echo "Erro: clang e clang++ não encontrados."
    exit 1
fi

export CC="$CC_COMPILER"
export CXX="$CXX_COMPILER"

# ============================================================
# Opções
# ============================================================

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

mkdir -p "$BUILD_DIR/logs"

# ============================================================
# Flags
# ============================================================

if [[ "$BUILD_TYPE" == "Release" ]]; then
    C_FLAGS="-O3 -DNDEBUG"
    CXX_FLAGS="-O3 -DNDEBUG -Wall -Wextra -Wno-unused-parameter -Wno-mismatched-tags"
else
    C_FLAGS="-O0 -g"
    CXX_FLAGS="-O0 -g -Wall -Wextra -Wno-unused-parameter -Wno-mismatched-tags"
fi

if [[ "$ENABLE_ASAN" == true || "${ASAN:-0}" == "1" ]]; then
    echo "==> AddressSanitizer e UndefinedBehaviorSanitizer ativados"

    C_FLAGS="$C_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer"
    CXX_FLAGS="$CXX_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer"
fi

# ============================================================
# ccache
# ============================================================

CMAKE_LAUNCHERS=()

if command -v ccache &>/dev/null; then
    echo "==> ccache encontrado"

    CMAKE_LAUNCHERS=(
        -DCMAKE_C_COMPILER_LAUNCHER=ccache
        -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
    )
fi

# ============================================================
# Configuração incremental do CMake
# ============================================================

cd "$BUILD_DIR"

CONFIG_FILE=".build-config"

CURRENT_CONFIG="$(
    printf '%s\n' \
        "CC=$CC_COMPILER" \
        "CXX=$CXX_COMPILER" \
        "BUILD_TYPE=$BUILD_TYPE" \
        "C_FLAGS=$C_FLAGS" \
        "CXX_FLAGS=$CXX_FLAGS" \
        "ASAN=$ENABLE_ASAN" \
        "CCACHE=${CMAKE_LAUNCHERS[*]}"
)"

NEEDS_CONFIGURE=false

if [[ ! -f CMakeCache.txt || ! -f build.ninja ]]; then
    NEEDS_CONFIGURE=true
elif [[ ! -f "$CONFIG_FILE" ]]; then
    NEEDS_CONFIGURE=true
elif [[ "$(cat "$CONFIG_FILE")" != "$CURRENT_CONFIG" ]]; then
    NEEDS_CONFIGURE=true
fi

# Verifica os compiladores armazenados no cache
if [[ -f CMakeCache.txt ]]; then
    # CMake may store compiler entries as FILEPATH or STRING,
    # depending on how the cache was initially created.
    CACHED_C_COMPILER="$(
        sed -n 's/^CMAKE_C_COMPILER:[^=]*=//p' CMakeCache.txt | head -n 1
    )"

    CACHED_CXX_COMPILER="$(
        sed -n 's/^CMAKE_CXX_COMPILER:[^=]*=//p' CMakeCache.txt | head -n 1
    )"

    if [[ "$CACHED_C_COMPILER" != "$CC_COMPILER" ||
          "$CACHED_CXX_COMPILER" != "$CXX_COMPILER" ]]; then

        echo "==> Compiladores incompatíveis no cache."
        echo "==> Limpando configuração CMake antiga."

        rm -rf CMakeCache.txt CMakeFiles build.ninja \
            cmake_install.cmake compile_commands.json

        NEEDS_CONFIGURE=true
    fi
fi

# ============================================================
# Logs
# ============================================================

TIMESTAMP="$(date '+%Y-%m-%d_%H-%M-%S')"

BUILD_LOG="logs/build_${TIMESTAMP}.log"
RUN_LOG="logs/run_${TIMESTAMP}.log"

# ============================================================
# Configuração CMake
# ============================================================

if [[ "$NEEDS_CONFIGURE" == true ]]; then
    echo "==> Configurando CMake com Ninja"
    echo "    C:   $CC"
    echo "    C++: $CXX"
    echo "    Tipo: $BUILD_TYPE"

    cmake -G Ninja \
        -DCMAKE_C_COMPILER="$CC_COMPILER" \
        -DCMAKE_CXX_COMPILER="$CXX_COMPILER" \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
        -DCMAKE_C_FLAGS="$C_FLAGS" \
        -DCMAKE_CXX_FLAGS="$CXX_FLAGS" \
        "${CMAKE_LAUNCHERS[@]}" \
        ..

    printf '%s\n' "$CURRENT_CONFIG" > "$CONFIG_FILE"
else
    echo "==> Configuração existente; mantendo build incremental."
fi

# ============================================================
# Número de threads
# ============================================================

MAX_THREADS="${MAX_THREADS:-16}"
THREADS="$(nproc)"

if [[ "$THREADS" -gt "$MAX_THREADS" ]]; then
    THREADS="$MAX_THREADS"
fi

echo "==> Compilando com Ninja ($THREADS threads)"

# ============================================================
# Build
# ============================================================

if [[ "$SAVE_LOGS" == true ]]; then
    set -o pipefail
    ninja -j "$THREADS" 2>&1 | tee "$BUILD_LOG"
else
    ninja -j "$THREADS"
fi

if [[ "$BUILD_ONLY" == true ]]; then
    echo "==> Build concluído com sucesso!"
    exit 0
fi

# ============================================================
# Execução
# ============================================================

if [[ ${#RUN_ARGS[@]} -eq 0 ]]; then
    RUN_ARGS=(
        run
        "$SCRIPT_DIR/src/ayla/src/GenericTypesIRTests.ayla"
        --dump
        ir
    )
fi

echo "==> Executando Ayla"

if [[ "$SAVE_LOGS" == true ]]; then
    set -o pipefail
    ./ayla "${RUN_ARGS[@]}" 2>&1 | tee "$RUN_LOG"
else
    ./ayla "${RUN_ARGS[@]}"
fi

# ============================================================
# Logs
# ============================================================

echo ""
echo "==> Logs:"
echo "    Build: $BUILD_LOG"
echo "    Run:   $RUN_LOG"
