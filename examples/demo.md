# slides-md-cpp

Markdown slides rendered by **C++23** compiled to *WebAssembly*.

---

## Inline formatting

*Emphasis*, **strong**, ***both***, and `code spans`.  
Intraword underscores stay literal: snake_case_name.

Escapes work too: \*not emphasis\*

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
