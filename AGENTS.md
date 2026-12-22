# Notes for coding agents

slides-md-cpp turns Markdown decks into HTML slides with a hand-written C++ CommonMark
parser. The same core runs natively in the `slides-md` CLI and in the browser as WASM.
Build commands and the source layout are in [BUILDING.md](BUILDING.md).

## Build and test

```sh
cmake --preset native-release && cmake --build --preset native-release
ctest --preset native-release
./format.sh --check
```

- **Check the compiler first.** The code needs GCC 15 or a recent clang (C++26 `#embed`;
  the clang preset uses new `-Wunsafe-buffer-usage-*` flags). GCC 14 and clang 19 fail with
  errors that look unrelated to your change. If the host toolchain is too old, run the CI
  checks in a container instead, from a copy of the source without a host-configured
  `build/` directory:
  `podman run --rm -v "$PWD:/src:Z" -w /src fedora:45 ci/check.sh clang` (or `gcc`).
- CI (`.github/workflows/check.yml`) runs exactly `ci/check.sh` for clang and GCC: build
  with warnings as errors, tests, `./format.sh --check` and `./tidy.sh` (findings are
  errors). Run it before calling a change done.
- Rebuild after changing anything in `web/`. `theme.css` and `presenter.js` are compiled
  into the CLI binary, so the CLI keeps serving the old files until it is rebuilt.
- Tests are doctest, in `tests/test_<area>.cpp`, one binary (`slides_md_tests`). Run a
  subset with `build/native-release/tests/slides_md_tests -tc="*emphasis*"`.

## Conventions

- `snake_case` for functions, variables and namespaces, `CamelCase` for types, `m_` prefix
  for members. Everything lives in `namespace slides_md`.
- Code is formatted with `./format.sh` (clang-format). Don't hand-format.
- Warnings are errors in the development presets, including clang's Safe Buffers
  warnings: use `std::span`, `std::string_view` and indices, not pointer arithmetic.
- Markdown behavior follows the [CommonMark spec](https://spec.commonmark.org). New syntax
  gets tests next to the existing ones for its area, usually as
  `CHECK(render_slide(...) == "<html>")` or `CHECK(inline_html(...) == ...)`.
- `src/core/` must not depend on Emscripten or the CLI. Browser-only code goes in
  `src/render/webgl2/` or `src/wasm/`.
- `web/presenter.js` is shared by the CLI output and the web viewer. Output must work when
  opened from `file://`, so don't add `fetch` of sibling files to the CLI path.
- Visual changes (theme, presenter) can't be unit tested: render `examples/demo.md` with the
  CLI and look at it in a browser before calling them done.

## Commits

One change per commit. Messages are a short imperative subject in sentence case with no
trailing period ("Add GFM tables with column alignment"), with a body when the reason
isn't obvious.

Pushing a `v*` tag builds a release in GitHub Actions; don't push tags unless asked.
