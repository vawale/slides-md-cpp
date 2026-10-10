#include "core/html_renderer.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace
{

    // Renders a single paragraph and strips the <p> wrapper.
    std::string inline_html(std::string_view markdown)
    {
        const auto html = revealcpp::render_slide(markdown);
        REQUIRE(html.starts_with("<p>"));
        REQUIRE(html.ends_with("</p>\n"));
        return html.substr(3, html.size() - 3 - 5);
    }

} // namespace

TEST_CASE("plain text is escaped")
{
    CHECK(inline_html("a < b & c") == "a &lt; b &amp; c");
}

TEST_CASE("emphasis and strong")
{
    CHECK(inline_html("*foo* bar") == "<em>foo</em> bar");
    CHECK(inline_html("_foo_ bar") == "<em>foo</em> bar");
    CHECK(inline_html("**foo** bar") == "<strong>foo</strong> bar");
    CHECK(inline_html("__foo__ bar") == "<strong>foo</strong> bar");
    CHECK(inline_html("***foo***") == "<em><strong>foo</strong></em>");
    CHECK(inline_html("*foo **bar** baz*") == "<em>foo <strong>bar</strong> baz</em>");
    CHECK(inline_html("**foo *bar* baz**") == "<strong>foo <em>bar</em> baz</strong>");
}

TEST_CASE("unmatched and non-flanking delimiters stay literal")
{
    CHECK(inline_html("a * foo bar*") == "a * foo bar*");
    CHECK(inline_html("*foo") == "*foo");
    CHECK(inline_html("foo*") == "foo*");
    CHECK(inline_html("*foo**") == "<em>foo</em>*");
    CHECK(inline_html("**foo*") == "*<em>foo</em>");
}

TEST_CASE("intraword underscores do not create emphasis")
{
    CHECK(inline_html("snake_case_name") == "snake_case_name");
    CHECK(inline_html("foo*bar*baz") == "foo<em>bar</em>baz");
}

TEST_CASE("rule of three")
{
    CHECK(inline_html("*foo**bar**baz*") == "<em>foo<strong>bar</strong>baz</em>");
    CHECK(inline_html("*foo**bar*") == "<em>foo**bar</em>");
}

TEST_CASE("code spans")
{
    CHECK(inline_html("`foo`") == "<code>foo</code>");
    CHECK(inline_html("`` foo ` bar ``") == "<code>foo ` bar</code>");
    CHECK(inline_html("` `` `") == "<code>``</code>");
    CHECK(inline_html("`<a>`") == "<code>&lt;a&gt;</code>");
    CHECK(inline_html("`*not emphasis*`") == "<code>*not emphasis*</code>");
    CHECK(inline_html("`foo\nbar`") == "<code>foo bar</code>");
    CHECK(inline_html("```foo``") == "```foo``");
}

TEST_CASE("backslash escapes")
{
    CHECK(inline_html(R"(\*not emphasis\*)") == "*not emphasis*");
    CHECK(inline_html(R"(\a)") == R"(\a)");
    CHECK(inline_html(R"(\`not code`)") == "`not code`");
}

TEST_CASE("line breaks")
{
    CHECK(inline_html("foo\nbar") == "foo\nbar");
    CHECK(inline_html("foo  \nbar") == "foo<br>\nbar");
    CHECK(inline_html("foo\\\nbar") == "foo<br>\nbar");
    CHECK(inline_html("foo \nbar") == "foo\nbar");
}
