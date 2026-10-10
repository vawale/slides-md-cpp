#!/usr/bin/env bash
# Runs clang-tidy over all C++ sources using the native-release compile database.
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
