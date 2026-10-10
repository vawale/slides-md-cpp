#pragma once

#include "core/ast.hpp"

#include <string_view>

namespace slides_md
{

    // Parses the inline content of a paragraph or heading (CommonMark subset):
    // backslash escapes, code spans, * and _ emphasis/strong, inline links
    // and images, URI autolinks, soft and hard line breaks. Lines are
    // separated by '\n'.
    [[nodiscard]] Inlines parse_inlines(std::string_view text);

} // namespace slides_md
