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

    struct SlideParts
    {
        std::string_view content;
        std::string_view notes; // markdown; empty if the slide has none
    };

    // Separates speaker notes from a slide, as in reveal.js: a line starting
    // with "Note:" (or "Notes:", any case, up to 3 spaces of indentation and
    // outside fenced code) begins the notes, which run to the end of the slide.
    // Text after the colon on that line belongs to the notes.
    [[nodiscard]] SlideParts split_notes(std::string_view slide);

} // namespace slides_md
