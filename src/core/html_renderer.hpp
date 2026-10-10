#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace revealcpp
{

    // Escapes &, <, >, " and ' for safe inclusion in HTML text and attributes.
    [[nodiscard]] std::string escape_html(std::string_view text);

    // Renders a single slide's markdown to an HTML fragment.
    // Scaffold stage: emits the escaped source in a <pre>; replaced by the real
    // block/inline parser in later milestones.
    [[nodiscard]] std::string render_slide(std::string_view slide_markdown);

    // Splits a deck into slides and renders each one.
    [[nodiscard]] std::vector<std::string> render_deck(std::string_view deck_markdown);

} // namespace revealcpp
