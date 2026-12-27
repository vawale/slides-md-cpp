#!/usr/bin/env bash
# Builds the distributable slides-md CLI inside an AlmaLinux 9 container
# (glibc 2.34, so the binary runs on most current distributions), with GCC 15
# from gcc-toolset-15 and Emscripten for the embedded WebGL2 renderer.
# Used by .github/workflows/release.yml; run locally with:
#   podman run --rm -v "$PWD:/src:Z" -w /src almalinux:9 ci/build-release.sh
set -euo pipefail

EMSDK_VERSION="${EMSDK_VERSION:-6.0.12}"

dnf -y -q install dnf-plugins-core
dnf config-manager --set-enabled crb
dnf -y -q install gcc-toolset-15-gcc-c++ gcc-toolset-15-libstdc++-devel cmake ninja-build \
    git python3.12 xz bzip2 file

# emsdk and emcc need Python >= 3.10, but AlmaLinux 9's python3 is 3.9 (and
# dnf depends on it), so put 3.12 first on PATH as python3 for this script.
mkdir -p /opt/python-shim
ln -sf /usr/bin/python3.12 /opt/python-shim/python3
export PATH="/opt/python-shim:$PATH"
if [[ ! -d /opt/emsdk ]]; then
    git clone --depth 1 https://github.com/emscripten-core/emsdk.git /opt/emsdk
fi
/opt/emsdk/emsdk install "$EMSDK_VERSION"
/opt/emsdk/emsdk activate "$EMSDK_VERSION"
# shellcheck disable=SC1091
source /opt/emsdk/emsdk_env.sh

# shellcheck disable=SC1091
source /opt/rh/gcc-toolset-15/enable
cmake --preset release
cmake --build --preset release
ctest --preset release

mkdir -p dist
cp build/release/slides-md dist/
strip dist/slides-md
file dist/slides-md
ldd dist/slides-md
dist/slides-md --version

# The archive attached to GitHub releases.
cp LICENSE dist/LICENSE
cp third_party/highlight.js/LICENSE dist/highlight.js-LICENSE
tar -czf dist/slides-md-linux-x86_64.tar.gz -C dist --owner=0 --group=0 \
    slides-md LICENSE highlight.js-LICENSE
