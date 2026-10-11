#!/usr/bin/env bash
# Runs clang-tidy over all C++ sources using the native-release compile database,
# then over the Emscripten-only sources (src/render/webgl2, src/wasm) using the
# wasm-release one, if that preset has been configured and em++ is on PATH.
#   ./tidy.sh         check
#   ./tidy.sh --fix   apply suggested fixes
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"
LLVM_BIN="${LLVM_BIN:-/opt/llvm-23/bin}"
BUILD_DIR="build/native-release"

if [[ ! -f "$BUILD_DIR/compile_commands.json" ]]; then
    cmake --preset native-release
fi

fix_args=()
if [[ "${1:-}" == "--fix" ]]; then
    fix_args=(-fix -format)
fi

"$LLVM_BIN/run-clang-tidy" \
    -clang-tidy-binary "$LLVM_BIN/clang-tidy" \
    -p "$BUILD_DIR" \
    -quiet \
    "${fix_args[@]}" \
    "$PWD/(src|tests)/.*\.cpp$"

WASM_BUILD_DIR="build/wasm"
if [[ -f "$WASM_BUILD_DIR/compile_commands.json" ]] && command -v em++ >/dev/null; then
    # clang-tidy needs the target, sysroot and include flags em++ adds implicitly.
    wasm_args=()
    for flag in $(em++ --cflags); do
        wasm_args+=("-extra-arg=$flag")
    done
    "$LLVM_BIN/run-clang-tidy" \
        -clang-tidy-binary "$LLVM_BIN/clang-tidy" \
        -p "$WASM_BUILD_DIR" \
        -quiet \
        "${wasm_args[@]}" \
        "${fix_args[@]}" \
        "$PWD/src/(render/webgl2|wasm)/.*\.cpp$"
else
    echo "Skipping Emscripten sources: configure the wasm-release preset and source emsdk_env.sh"
fi
