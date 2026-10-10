#pragma once

#include <string_view>
#include <vector>

namespace slides_md
{

    // Splits a markdown deck into per-slide markdown sources.
    // A line consisting only of "---" (surrounding whitespace allowed) separates
    // slides, except inside fenced code blocks (same fence rules as the block parser).
    // Returned views point into `deck`, which must outlive them.
    [[nodiscard]] std::vector<std::string_view> split_slides(std::string_view deck);

} // namespace slides_md
