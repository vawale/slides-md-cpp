#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

namespace slides_md
{

    // Opening line of a fenced code block, e.g. "```cpp" or "~~~~ python".
    struct Fence
    {
        char character;        // '`' or '~'
        std::size_t length;    // number of fence characters (>= 3)
        std::size_t indent;    // spaces before the fence (0-3), removed from content lines
        std::string_view info; // trimmed text after the fence, e.g. "cpp" or "pointcloud src=x.ply"
    };

    // Recognizes a CommonMark opening code fence: 0-3 spaces of indent, then at
    // least three backticks or tildes. A backtick fence's info string cannot
    // contain backticks (so "```foo```" stays an inline code span).
    [[nodiscard]] std::optional<Fence> parse_fence_opening(std::string_view line);

    // True if `line` closes `opening`: 0-3 spaces of indent, a run of the same
    // character at least as long as the opening, then only whitespace.
    [[nodiscard]] bool is_fence_closing(std::string_view line, const Fence &opening);

} // namespace slides_md
