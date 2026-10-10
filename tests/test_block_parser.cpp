#include "core/block_parser.hpp"
#include "core/html_renderer.hpp"

#include <doctest/doctest.h>

#include <variant>

using slides_md::render_slide;

TEST_CASE("ATX headings of all levels")
{
    CHECK(render_slide("# h1") == "<h1>h1</h1>\n");
    CHECK(render_slide("###### h6") == "<h6>h6</h6>\n");
    CHECK(render_slide("####### h7") == "<p>####### h7</p>\n");
}

TEST_CASE("ATX heading edge cases")
{
    CHECK(render_slide("#5 bolt") == "<p>#5 bolt</p>\n");
    CHECK(render_slide("   ## indented") == "<h2>indented</h2>\n");
    CHECK(render_slide("## closed ##") == "<h2>closed</h2>\n");
    CHECK(render_slide("# foo#") == "<h1>foo#</h1>\n");
    CHECK(render_slide("#") == "<h1></h1>\n");
    CHECK(render_slide("# *emph* title") == "<h1><em>emph</em> title</h1>\n");
}

TEST_CASE("paragraphs are separated by blank lines")
{
    CHECK(render_slide("aaa\nbbb\n\nccc") == "<p>aaa\nbbb</p>\n<p>ccc</p>\n");
    CHECK(render_slide("  aaa\n   bbb  ") == "<p>aaa\nbbb</p>\n");
}

TEST_CASE("heading interrupts a paragraph")
{
    CHECK(render_slide("text\n# Title\nmore") == "<p>text</p>\n<h1>Title</h1>\n<p>more</p>\n");
}

TEST_CASE("parse_document builds the AST")
{
    const auto document = slides_md::parse_document("## Hi\n\nthere");
    REQUIRE(document.blocks.size() == 2);
    const auto *heading = std::get_if<slides_md::Heading>(&document.blocks.front());
    REQUIRE(heading != nullptr);
    CHECK(heading->level == 2);
    CHECK(std::holds_alternative<slides_md::Paragraph>(document.blocks.back()));
}
