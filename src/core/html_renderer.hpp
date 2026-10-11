#pragma once

#include "core/ast.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace slides_md
{

    // Escapes &, <, >, " and ' for safe inclusion in HTML text and attributes.
    [[nodiscard]] std::string escape_html(std::string_view text);

    // Renders a parsed document to an HTML fragment, one block per line.
    [[nodiscard]] std::string render_html(const Document &document);

    // Renders speaker notes markdown as <aside class="notes">, which the
    // presenter hides and shows in the speaker view. Empty if there are none.
    [[nodiscard]] std::string render_notes(std::string_view notes_markdown);

    // Parses and renders a single slide's markdown, including its notes.
    [[nodiscard]] std::string render_slide(std::string_view slide_markdown);

    // Splits a deck into slides and renders each one.
    [[nodiscard]] std::vector<std::string> render_deck(std::string_view deck_markdown);

} // namespace slides_md
