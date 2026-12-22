#!/usr/bin/env bash
# Builds with all warnings as errors and ASAN/UBSan, runs the tests and, for
# clang, also checks formatting and runs clang-tidy. Runs in a Fedora 45
# container (clang 23, GCC 16), without Emscripten: the CLI is built with the
# threejs renderer only, and the release build covers webgl2.
# Used by .github/workflows/check.yml; run locally with:
#   podman run --rm -v "$PWD:/src:Z" -w /src fedora:45 ci/check.sh clang   # or gcc
set -euo pipefail

compiler="${1:?usage: ci/check.sh clang|gcc}"
case "$compiler" in
    clang) preset=native-release ;;
    gcc) preset=native-release-gcc ;;
    *) echo "unknown compiler '$compiler' (expected clang or gcc)" >&2; exit 2 ;;
esac

dnf -y -q install cmake ninja-build git gcc-c++ libasan libubsan \
    clang clang-tools-extra compiler-rt python3

# The checkout belongs to another user inside the container; format.sh needs git.
git config --global --add safe.directory "$PWD"

cmake --preset "$preset" -DSLIDES_MD_CLI_RENDERERS=threejs
cmake --build --preset "$preset"
ctest --preset "$preset"

if [[ "$compiler" == clang ]]; then
    ./format.sh --check
    LLVM_BIN=/usr/bin ./tidy.sh
fi
