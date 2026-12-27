# Building slides-md-cpp

## Requirements

- CMake 3.28+ and Ninja
- **GCC 15** or a recent **clang** (the scripts default to LLVM 23). The CLI uses C++26
  `#embed`, so GCC 14 does not work, and clang 19 rejects the preset's warning flags.
- [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) for the web
  viewer and for the CLI's `webgl2` renderer, with `EMSDK` set
  (`source /path/to/emsdk/emsdk_env.sh`)
- Sanitizer runtimes for the development presets (`libasan`, `libubsan` for GCC)

No suitable compiler? Run the CI checks (build, tests, format, clang-tidy) in a Fedora 45
container, which has clang 23 and GCC 16. Use a clean checkout, without a host-configured
`build/` directory:

```sh
podman run --rm -v "$PWD:/src:Z" -w /src fedora:45 ci/check.sh clang   # or gcc
```

## Development build and tests

Warnings as errors, debug symbols, ASAN/UBSan:

```sh
source ~/emsdk/emsdk_env.sh
cmake --preset native-release        # clang, with Safe Buffers warnings
cmake --build --preset native-release
ctest --preset native-release
```

`native-release-gcc` is the same with GCC.

The CLI's point cloud renderers are chosen with `SLIDES_MD_CLI_RENDERERS` (default
`threejs;webgl2`). `webgl2` is a WASM module embedded in the native binary, built in a nested
Emscripten build (`build/<preset>/webgl2/`). To skip Emscripten, pass a prebuilt module with
`-DSLIDES_MD_WEBGL2_JS=build/wasm/web/slides_md_webgl2.js`, or leave the renderer out with
`-DSLIDES_MD_CLI_RENDERERS=threejs`.

## Web viewer

```sh
cmake --preset wasm-release
cmake --build --preset wasm-release
python3 -m http.server -d build/wasm/web 8000
```

Open <http://localhost:8000/?deck=demo.md>, or <http://localhost:8000/edit.html> for the
live editor. Add `&renderer=threejs` to change the point cloud renderer. `?deck=` only loads
decks from the same site as the viewer.

`.github/workflows/pages.yml` publishes this build, with `examples/demo.md` as the default
deck, to <https://vawale.github.io/slides-md-cpp/> on every push to `master`. It runs
`ci/build-web.sh`, which also works locally from a clean checkout:

```sh
podman run --rm -v "$PWD:/src:Z" -w /src fedora:45 ci/build-web.sh
```

## Release binary

The `release` preset builds a distributable CLI: no warnings or sanitizers, static
libstdc++ (on Fedora this needs `libstdc++-static`):

```sh
cmake --preset release && cmake --build --preset release
```

Release binaries are built in an AlmaLinux 9 container with GCC 15, so they run on any
x86-64 Linux with glibc 2.34 or newer. The same build runs locally (writes `dist/slides-md`
and the archive for the release):

```sh
podman run --rm -v "$PWD:/src:Z" -w /src almalinux:9 ci/build-release.sh
```

Use a clean checkout: a `build/release` directory configured on the host makes it fail.

To release version X.Y.Z: set it in `project()` in `CMakeLists.txt`, write the release notes in
`docs/releases/vX.Y.Z.md`, commit and push, then push the tag `vX.Y.Z`. GitHub Actions
(`.github/workflows/release.yml`) runs the same script and publishes a GitHub release with
those notes and the archive.

## Formatting and static analysis

```sh
./format.sh           # clang-format in place (--check for CI)
./tidy.sh             # clang-tidy over src/ and tests/ (--fix to apply fixes)
```

Both default to the LLVM 23 tools in `/opt/llvm-23/bin` (override with `CLANG_FORMAT` /
`LLVM_BIN`).

## Layout

- `src/core/`: the C++ library: slide splitting, Markdown parsing, HTML rendering, PLY
  loading. No Emscripten dependency.
- `src/cli/`: the `slides-md` tool. Embeds `web/theme.css` and `web/presenter.js` with
  `#embed`.
- `src/render/`: point cloud rendering: portable camera math (`orbit_camera`) and the
  Emscripten-only WebGL2 view (`src/render/webgl2/`).
- `src/wasm/bindings.cpp`: embind bindings for the web viewer.
- `web/`: `presenter.js` (navigation, scaling, speaker view, widgets; shared by the CLI and
  the web viewer), `theme.css`, `index.html` with `shell.js` (web viewer), and `edit.html`
  with `editor.js`, `editor_files.js` and `editor.css` (live editor, which previews with the
  web viewer and keeps added files in IndexedDB).
- `third_party/highlight.js/`: unmodified files of highlight.js 11.9.0 from cdnjs, embedded in
  the CLI and copied to the web viewer. To update, replace them all with one newer version.
- `tests/`: doctest unit tests, built natively.
