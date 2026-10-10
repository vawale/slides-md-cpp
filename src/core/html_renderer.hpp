#pragma once

#include "core/ast.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace revealcpp
{

    // Escapes &, <, >, " and ' for safe inclusion in HTML text and attributes.
    [[nodiscard]] std::string escape_html(std::string_view text);

    // Renders a parsed document to an HTML fragment, one block per line.
    [[nodiscard]] std::string render_html(const Document &document);

    // Parses and renders a single slide's markdown.
    [[nodiscard]] std::string render_slide(std::string_view slide_markdown);

    // Splits a deck into slides and renders each one.
    [[nodiscard]] std::vector<std::string> render_deck(std::string_view deck_markdown);

} // namespace revealcpp
