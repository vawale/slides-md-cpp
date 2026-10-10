#!/usr/bin/env bash
# Formats all C++ sources with clang-format.
#   ./format.sh          format files in place
#   ./format.sh --check  report unformatted files and exit non-zero (for CI)
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"
CLANG_FORMAT="${CLANG_FORMAT:-$(command -v /opt/llvm-23/bin/clang-format || command -v clang-format)}"

mapfile -t files < <(git ls-files --cached --others --exclude-standard -- '*.cpp' '*.hpp' '*.h')
if [[ ${#files[@]} -eq 0 ]]; then
    exit 0
fi

if [[ "${1:-}" == "--check" ]]; then
    "$CLANG_FORMAT" --dry-run --Werror "${files[@]}"
else
    "$CLANG_FORMAT" -i "${files[@]}"
fi
