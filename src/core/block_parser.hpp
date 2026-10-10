#pragma once

#include "core/ast.hpp"

#include <string_view>

namespace slides_md
{

    // Parses one slide's markdown into a block-level document.
    // Supported so far: ATX headings, fenced code blocks, paragraphs,
    // blockquotes, lists and GFM tables.
    [[nodiscard]] Document parse_document(std::string_view markdown);

} // namespace slides_md
