#include "core/html_renderer.hpp"

#include <doctest/doctest.h>

TEST_CASE("escape_html escapes special characters")
{
    CHECK(revealcpp::escape_html(R"(<a href="x">&'</a>)") == "&lt;a href=&quot;x&quot;&gt;&amp;&#39;&lt;/a&gt;");
}

TEST_CASE("render_deck renders one fragment per slide")
{
    const auto html = revealcpp::render_deck("a < b\n---\nc");
    REQUIRE(html.size() == 2);
    CHECK(html[0] == "<pre>a &lt; b\n</pre>");
    CHECK(html[1] == "<pre>c</pre>");
}
