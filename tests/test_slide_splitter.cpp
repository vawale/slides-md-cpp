#include "core/slide_splitter.hpp"

#include <doctest/doctest.h>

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
