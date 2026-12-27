# slides-md-cpp

Write slides in Markdown, present them in the browser. A hand-written C++23 CommonMark
parser (with GFM tables) turns a `.md` deck into HTML slides.

Inspired by [reveal.js](https://revealjs.com) and its markdown plugin; not affiliated with
or endorsed by the reveal.js project.

[![A demo deck: text, code and table slides, then a point cloud being orbited](docs/demo.gif)](https://vawale.github.io/slides-md-cpp/)

**[Try the live demo](https://vawale.github.io/slides-md-cpp/)**: arrow keys or swipe to
navigate, drag the point cloud to orbit it. Or
**[write your own deck in the live editor](https://vawale.github.io/slides-md-cpp/edit.html)**,
with nothing to install. Images and PLY files you add there stay in your browser; they are
not uploaded.

## Write a deck

Slides are separated by lines containing only `---`:

````md
# My talk

Markdown with **emphasis**, `code`, links, images, lists, quotes and tables.

---

## Code

```cpp
std::println("Hello!");
```

Note:
Speaker notes start at a `Note:` line and are never shown on the slide.
````

See [`examples/demo.md`](examples/demo.md) for a deck that uses every feature.

## Present it

**As one HTML file** with the `slides-md` command-line tool. Download it from
[Releases](https://github.com/vawale/slides-md-cpp/releases) (x86-64 Linux) or
[build it](BUILDING.md), then:

```sh
slides-md talk.md                  # writes talk.html, open it straight from disk
slides-md talk.md --embed-images   # also inlines local images
slides-md --help                   # all options
```

The file needs no network: styles, scripts, code highlighting and point clouds are all in it.
Two exceptions: images, unless you pass `--embed-images`, and point clouds drawn with the
optional `threejs` renderer, which loads three.js from a CDN.

Code is highlighted for the [common languages of highlight.js](https://highlightjs.org) (C++,
Python, Bash, JSON, Rust and so on) and CMake.

**In the browser**, rendered live by the same C++ core compiled to WebAssembly: serve the
[web viewer build](BUILDING.md#web-viewer) next to your deck and open
`http://localhost:8000/?deck=talk.md`. Edit the `.md` and refresh, or open
`http://localhost:8000/edit.html?deck=talk.md` to edit with a live preview. The editor keeps
a draft in the browser; download the `.md` to save it.

While presenting: arrow keys, space or swipe to navigate, Home/End, and **S** for the speaker view
(current and next slide, notes, timer).

## Point clouds

Show a 3D point cloud from a PLY file (ASCII or binary, `x y z` plus optional colors) that
the audience can orbit and zoom:

````md
```pointcloud src="scan.ply" up=-y point-size=2
```
````

| Attribute | Meaning |
|---|---|
| `src` | PLY file, relative to the deck |
| `up=-y` | Camera-frame data (y down, z forward), viewed from the sensor |
| `point-size` | Point size in pixels (default 2) |
| `max-points` | Point budget after downsampling (default 300000) |
| `height` | Widget height in pixels (default 460) |
| `background` | Background color, e.g. `#000` |
| `auto-rotate` | Slowly orbit the cloud |
| `renderer` | `webgl2` (default, C++ compiled to WASM) or `threejs` |

## Status

Planned: a WebGPU renderer, vertical slides and fragments.

## Contributing

Build, test and project layout: [BUILDING.md](BUILDING.md). Working with a coding agent:
[AGENTS.md](AGENTS.md).

## License

[MIT](LICENSE). Includes [highlight.js](third_party/highlight.js/LICENSE) (BSD 3-Clause).
