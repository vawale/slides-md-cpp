# slides-md-cpp

Write slides in Markdown, present them in the browser. A hand-written C++23 CommonMark
parser (with GFM tables) turns a `.md` deck into HTML slides. The same C++ core powers two
ways of using it.

Inspired by [reveal.js](https://revealjs.com) and its markdown plugin; not affiliated with
or endorsed by the reveal.js project.

## Two ways to use it

| | Command-line tool (`slides-md`) | Web viewer (WebAssembly) |
|---|---|---|
| **What it does** | Converts `talk.md` into one HTML file, ahead of time | Loads `talk.md` in the browser and renders it there with the C++ core compiled to WASM |
| **Output** | A single self-contained `talk.html` | `index.html` + `slides_md.{js,wasm}` + your `.md` |
| **Needs a server?** | No, open the file directly (`file://`) | Yes, any static server (`python3 -m http.server`) |
| **Editing** | Re-run `slides-md` after changing the deck | Edit the `.md` and refresh the browser, no rebuild |
| **Best for** | Sharing, emailing, archiving, presenting anywhere | Writing a deck, hosting decks on a website |

Both use the same theme and `presenter.js` (navigation, scaling, highlighting), so a deck
looks and behaves the same either way.

### Status

Working today:

- Markdown: headings, paragraphs, emphasis, code spans, fenced code blocks, links, images,
  autolinks, lists (nested, tight/loose), blockquotes, GFM tables. Slides are separated by `---`.
- Syntax highlighting with highlight.js, keyboard navigation, `#/n` slide URLs, scale-to-fit.
- CLI: theme and scripts compiled into the binary; `--embed-images` inlines local images.
- Point clouds from PLY files, rendered with three.js or a C++ WebGL2 renderer (see below).

Planned:

- **Fully offline CLI output**: highlight.js is still loaded from a CDN. Without a network
  everything works, but code blocks are not colored.
- **Live editing** in the web viewer: reload on save and an in-browser editor. Today the
  viewer re-renders the deck on each page load.
- **C++ WebGL2 renderer in CLI output**: today it is only available in the web viewer.
  The CLI will get `--renderer=threejs|webgl2` to choose what gets embedded.
- **WebGPU renderer**, as a third choice behind the same packed data format.
- Speaker notes, vertical slides, fragments.

## Point clouds

````md
```pointcloud src="scan.ply" up=-y point-size=2
```
````

| Attribute | Meaning |
|---|---|
| `src` | PLY file (ASCII or binary, `x y z` plus optional `red green blue`), relative to the deck |
| `max-points` | Point budget after voxel downsampling (default 300000) |
| `point-size` | Point size in pixels (default 2) |
| `up=-y` | Camera-frame data (y down, z forward, e.g. Zivid), viewed from the sensor |
| `height` | Widget height in pixels (default 460) |
| `background` | Background color, e.g. `#000` |
| `auto-rotate` | Slowly orbit the cloud |
| `renderer` | `threejs` (default) or `webgl2`; overrides the deck-wide choice |

Drag to orbit, scroll to zoom. To pan, right-drag (three.js), or shift-drag or middle-drag (webgl2).
The C++ core parses, downsamples and packs
the PLY into a compact format (16-bit positions, 8-bit colors). The CLI does this once and
embeds the result in the HTML; the web viewer does it in the browser with WASM.

Renderers, all fed the same packed data:

- `threejs`: three.js, loaded from a CDN when a point cloud slide is first shown.
- `webgl2`: written in C++ (`src/render/`) against raw WebGL2 and compiled to a separate
  ~100 KB WASM module (`slides_md_webgl2.js`), loaded on first use. It frames and orbits the
  cloud like three.js. In the web viewer, `?renderer=webgl2` selects it for the whole deck.

## Command-line tool

`slides-md` turns a deck into one self-contained HTML file. The theme and presenter
script are compiled into the binary (C++26 `#embed`), so the binary needs no other
files, and the output opens straight from disk:

```sh
slides-md talk.md                     # writes talk.html
slides-md talk.md --embed-images      # also inlines local images as data: URIs
slides-md talk.md -o - --title "Talk" # write to stdout
```

Only highlight.js is loaded from a CDN, for code highlighting.

Build a distributable binary (no sanitizers, static libstdc++; on Fedora this needs
`libstdc++-static`):

```sh
cmake --preset release && cmake --build --preset release
```

## Layout

- `src/core/` — pure C++ library (slide splitting, parsing, HTML rendering). No Emscripten dependency.
- `src/cli/` — the `slides-md` command-line tool.
- `src/render/` — point cloud renderers: portable camera math (`orbit_camera`, tested natively)
  and the Emscripten-only WebGL2 view in `src/render/webgl2/`.
- `src/wasm/bindings.cpp` — embind bindings (`renderDeck(markdown) -> string[]`).
- `web/` — `presenter.js` (navigation, scaling, highlight.js, widget registry, shared with the CLI),
  `shell.js` (WASM viewer loader) and the theme.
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

## Web viewer (WebAssembly build)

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
                      # also checks the Emscripten-only sources if build/wasm is configured
```

Both default to the LLVM 23 tools in `/opt/llvm-23/bin` (override with `CLANG_FORMAT` / `LLVM_BIN`).
Naming: `snake_case` for functions, variables and namespaces; `CamelCase` for types.
Clang builds (including Emscripten) also enable the
[Safe Buffers](https://clang.llvm.org/docs/SafeBuffers.html) `-Wunsafe-buffer-usage*` warnings.
