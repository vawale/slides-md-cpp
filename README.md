# slides-md-cpp

Turns Markdown into HTML slides: a hand-written C++23 markdown parser, compiled to
WebAssembly, renders a `.md` deck as slides in the browser.

Inspired by [reveal.js](https://revealjs.com) and its markdown plugin; not affiliated with
or endorsed by the reveal.js project.

## Layout

- `src/core/` — pure C++ library (slide splitting, parsing, HTML rendering). No Emscripten dependency.
- `src/wasm/bindings.cpp` — embind bindings (`renderDeck(markdown) -> string[]`).
- `web/` — thin JS shell (navigation, scaling, highlight.js, widget registry) and theme.
- `tests/` — doctest unit tests, built natively.

## Native build and tests

Warnings as errors, `-g` debug symbols, and ASAN/UBSan enabled:

```sh
cmake --preset native-release
cmake --build --preset native-release
ctest --preset native-release
```

`native-release` uses clang (more warnings, incl. Safe Buffers); `native-release-gcc` is the same with GCC.
Both need sanitizer runtimes (`libasan`, `libubsan` for GCC).

## WebAssembly build

Requires [emsdk](https://emscripten.org/docs/getting_started/downloads.html) with `EMSDK` set
(`source /path/to/emsdk/emsdk_env.sh`).

```sh
cmake --preset wasm-release
cmake --build --preset wasm-release
python3 -m http.server -d build/wasm/web 8000
```

Open <http://localhost:8000/?deck=demo.md>. Navigate with arrow keys, space, Home/End.

## Formatting and static analysis

```sh
./format.sh           # clang-format in place (./format.sh --check for CI)
./tidy.sh             # clang-tidy over src/ and tests/ (./tidy.sh --fix to apply fixes)
```

Both default to the LLVM 23 tools in `/opt/llvm-23/bin` (override with `CLANG_FORMAT` / `LLVM_BIN`).
Naming: `snake_case` for functions, variables and namespaces; `CamelCase` for types.
Clang builds (including Emscripten) also enable the
[Safe Buffers](https://clang.llvm.org/docs/SafeBuffers.html) `-Wunsafe-buffer-usage*` warnings.
