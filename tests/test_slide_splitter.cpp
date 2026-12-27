#include "core/slide_splitter.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

using slides_md::split_slides;

TEST_CASE("single slide without separator")
{
    const auto slides = split_slides("# Hello\n");
    REQUIRE(slides.size() == 1);
    CHECK(slides[0] == "# Hello\n");
}

TEST_CASE("splits on --- lines")
{
    const auto slides = split_slides("# A\n---\n# B\n  ---  \n# C");
    REQUIRE(slides.size() == 3);
    CHECK(slides[0] == "# A\n");
    CHECK(slides[1] == "# B\n");
    CHECK(slides[2] == "# C");
}

TEST_CASE("does not split inside fenced code")
{
    const auto slides = split_slides("```yaml\n---\nkey: v\n```\n---\nnext");
    REQUIRE(slides.size() == 2);
    CHECK(slides[0] == "```yaml\n---\nkey: v\n```\n");
    CHECK(slides[1] == "next");
}

TEST_CASE("uses the same closing-fence rules as the block parser")
{
    // A shorter inner ``` does not close a ```` fence.
    const auto slides = split_slides("````md\n```\n---\n```\n````\n---\nnext");
    REQUIRE(slides.size() == 2);
    CHECK(slides[1] == "next");
}

TEST_CASE("empty deck has no slides")
{
    CHECK(split_slides("").empty());
}

TEST_CASE("slide_start_lines gives the first line of each slide")
{
    using Lines = std::vector<std::size_t>;
    using slides_md::slide_start_lines;
    CHECK(slide_start_lines("").empty());
    CHECK(slide_start_lines("# A") == Lines{ 0 });
    CHECK(slide_start_lines("# A\n\n---\n\n# B\n  ---  \n# C") == Lines{ 0, 3, 6 });
    // Empty slides count; a separator with nothing after it starts no slide.
    CHECK(slide_start_lines("---\n---\n# C\n---\n") == Lines{ 0, 1, 2 });
    // Separators inside fenced code don't.
    CHECK(slide_start_lines("```\n---\n```\n---\nnext") == Lines{ 0, 4 });
}

TEST_CASE("split_notes separates speaker notes")
{
    using slides_md::split_notes;
    const auto parts = split_notes("# Title\n\nBody\n\nNote: Say **this**\nand that\n");
    CHECK(parts.content == "# Title\n\nBody\n\n");
    CHECK(parts.notes == "Say **this**\nand that\n");

    CHECK(split_notes("A\nnotes:\n- one\n").notes == "\n- one\n");
    CHECK(split_notes("A\n   NOTE: x").notes == "x");
    CHECK(split_notes("A\n").notes.empty());
    CHECK(split_notes("A\n").content == "A\n");
    // Not a marker: inside code, indented code, or mid-line.
    CHECK(split_notes("```\nNote: code\n```\n").notes.empty());
    CHECK(split_notes("    Note: code\n").notes.empty());
    CHECK(split_notes("A Note: inline\n").notes.empty());
    CHECK(split_notes("Notebook: no\n").notes.empty());
}
