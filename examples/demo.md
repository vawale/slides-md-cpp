# slides-md-cpp

Markdown slides rendered by **C++23** compiled to *WebAssembly*.

Note:
These are speaker notes: press **S** to open the speaker view. Notes start at a
`Note:` line and run to the end of the slide; they are never shown on the slide.

---

## Inline formatting

*Emphasis*, **strong**, ***both***, and `code spans`.  
Intraword underscores stay literal: snake_case_name.

Escapes work too: \*not emphasis\*

---

## Lists and quotes

- Hand-written **CommonMark** parser
  - container blocks: lists, quotes
  - leaf blocks: headings, code, paragraphs
- Compiled to *WebAssembly*

1. Write `deck.md`
2. Serve it
3. Present

> Any sufficiently advanced slide deck is indistinguishable from a markdown file.

---

## Images and links

![Markdown to slides pipeline](pipeline.svg "How slides-md-cpp works")

Source on [GitHub](https://github.com/vawale/slides-md-cpp), spec at <https://spec.commonmark.org>.

---

## Code

```cpp
#include <print>

int main() {
    std::println("Hello from {}!", "WASM");
}
```

---

## Table

| Feature              | Status  |
|----------------------|:-------:|
| Headings, emphasis   | done    |
| Code highlighting    | done    |
| Links and images     | done    |
| Lists and quotes     | done    |
| Tables               | done    |
| Point clouds         | done    |

---

## Point clouds

```pointcloud src="scan.ply" up=-y point-size=3 height=500
```

Note:
- Drag to orbit, scroll or pinch to zoom
- Drawn by the C++ WebGL2 renderer

---

## The end

Press ← / → or swipe to navigate, S for the speaker view.

Try it yourself in the [live editor](https://vawale.github.io/slides-md-cpp/edit.html).
