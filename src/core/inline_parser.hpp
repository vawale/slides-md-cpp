#pragma once

#include "core/ast.hpp"

#include <string_view>

namespace revealcpp
{

    // Parses the inline content of a paragraph or heading (CommonMark subset):
    // backslash escapes, code spans, * and _ emphasis/strong, soft and hard
    // line breaks. Lines are separated by '\n'.
    [[nodiscard]] Inlines parse_inlines(std::string_view text);

} // namespace revealcpp
