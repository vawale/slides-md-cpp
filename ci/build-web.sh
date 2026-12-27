#!/usr/bin/env bash
# Builds the web viewer (WASM) with the example deck into build/wasm/web, a
# complete static site. Runs in a Fedora 45 container with Emscripten.
# Used by .github/workflows/pages.yml; run locally with:
#   podman run --rm -v "$PWD:/src:Z" -w /src fedora:45 ci/build-web.sh
set -euo pipefail

EMSDK_VERSION="${EMSDK_VERSION:-6.0.12}" # keep in step with ci/build-release.sh

dnf -y -q install cmake ninja-build git python3 xz bzip2

if [[ ! -d /opt/emsdk ]]; then
    git clone --depth 1 https://github.com/emscripten-core/emsdk.git /opt/emsdk
fi
/opt/emsdk/emsdk install "$EMSDK_VERSION"
/opt/emsdk/emsdk activate "$EMSDK_VERSION"
# shellcheck disable=SC1091
source /opt/emsdk/emsdk_env.sh

cmake --preset wasm-release
cmake --build --preset wasm-release
