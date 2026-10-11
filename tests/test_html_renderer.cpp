#include "core/html_renderer.hpp"

#include <doctest/doctest.h>

TEST_CASE("escape_html escapes special characters")
{
    CHECK(slides_md::escape_html(R"(<a href="x">&'</a>)") == "&lt;a href=&quot;x&quot;&gt;&amp;&#39;&lt;/a&gt;");
}

TEST_CASE("render_deck renders one fragment per slide")
{
    const auto html = slides_md::render_deck("# a < b\n---\nc");
    REQUIRE(html.size() == 2);
    CHECK(html[0] == "<h1>a &lt; b</h1>\n");
    CHECK(html[1] == "<p>c</p>\n");
}

TEST_CASE("speaker notes render as a hidden aside after the slide")
{
    CHECK(
        slides_md::render_slide("# T\n\nNote: *hi*\n")
        == "<h1>T</h1>\n<aside class=\"notes\">\n<p><em>hi</em></p>\n</aside>\n");
    CHECK(slides_md::render_slide("# T\nNote:\n\n") == "<h1>T</h1>\n");
}
