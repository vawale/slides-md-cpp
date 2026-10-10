# slides-md-cpp

Markdown slides rendered by **C++23** compiled to *WebAssembly*.

---

## Inline formatting

*Emphasis*, **strong**, ***both***, and `code spans`.  
Intraword underscores stay literal: snake_case_name.

Escapes work too: \*not emphasis\*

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

| Feature   | Status  |
|-----------|:-------:|
| Splitting | done    |
| Headings  | next    |
| Tables    | planned |

---

## The end

Press ← / → to navigate.
