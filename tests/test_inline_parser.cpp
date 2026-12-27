#include "core/html_renderer.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace
{

    // Renders a single paragraph and strips the <p> wrapper.
    std::string inline_html(std::string_view markdown)
    {
        const auto html = slides_md::render_slide(markdown);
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

TEST_CASE("links that could run scripts keep only their text")
{
    CHECK(inline_html("[*a* b](javascript:alert(1))") == "<em>a</em> b");
    CHECK(inline_html("[a](JavaScript:alert(1))") == "a");
    CHECK(inline_html("[a](<java\tscript:alert(1)>)") == "a");
    CHECK(inline_html("[a](<\x01 javascript:alert(1)>)") == "a");
    CHECK(inline_html("[a](javascript&#58;alert(1))").find("href=\"javascript:") == std::string::npos);
    CHECK(inline_html("[a](vbscript:x)") == "a");
    CHECK(inline_html("[a](data:text/html,x)") == "a");
    // Not a scheme, or a harmless one.
    CHECK(inline_html("[a](docs/javascript:x)") == "<a href=\"docs/javascript:x\">a</a>");
    CHECK(inline_html("[a](mailto:a@b.c)") == "<a href=\"mailto:a@b.c\">a</a>");
}

TEST_CASE("inline links")
{
    CHECK(inline_html("[link](/uri \"title\")") == "<a href=\"/uri\" title=\"title\">link</a>");
    CHECK(inline_html("[link](/uri)") == "<a href=\"/uri\">link</a>");
    CHECK(inline_html("[link]()") == "<a href=\"\">link</a>");
    CHECK(inline_html("[link](<>)") == "<a href=\"\">link</a>");
    CHECK(inline_html("[link](</my uri>)") == "<a href=\"/my uri\">link</a>");
    CHECK(inline_html("[link](foo(and(bar)))") == "<a href=\"foo(and(bar))\">link</a>");
    CHECK(inline_html("[link](foo\\)\\:)") == "<a href=\"foo):\">link</a>");
    CHECK(inline_html("[link](/url 'title')") == "<a href=\"/url\" title=\"title\">link</a>");
    CHECK(inline_html("[link](/url (title))") == "<a href=\"/url\" title=\"title\">link</a>");
    CHECK(inline_html("[a](<b)c>)") == "<a href=\"b)c\">a</a>");
}

TEST_CASE("link text can contain inline formatting")
{
    CHECK(
        inline_html("[link *foo **bar** `#`*](/uri)")
        == "<a href=\"/uri\">link <em>foo <strong>bar</strong> <code>#</code></em></a>");
    CHECK(inline_html("*[foo*](/uri)") == "*<a href=\"/uri\">foo*</a>");
}

TEST_CASE("links cannot contain other links")
{
    CHECK(inline_html("[foo [bar](/uri)](/uri)") == "[foo <a href=\"/uri\">bar</a>](/uri)");
}

TEST_CASE("invalid link syntax stays literal")
{
    CHECK(inline_html("[link] (/uri)") == "[link] (/uri)");
    CHECK(inline_html("[link](/my uri)") == "[link](/my uri)");
    CHECK(inline_html("[link](foo(and(bar))") == "[link](foo(and(bar))");
    CHECK(inline_html("[link") == "[link");
    CHECK(inline_html("link]") == "link]");
    // Code spans bind tighter than link brackets (CommonMark example 524).
    CHECK(inline_html("[foo`](/uri)`") == "[foo<code>](/uri)</code>");
}

TEST_CASE("link attributes are escaped")
{
    CHECK(
        inline_html("[x](/a?b=1&c=2 \"say \\\"hi\\\"\")")
        == "<a href=\"/a?b=1&amp;c=2\" title=\"say &quot;hi&quot;\">x</a>");
}

TEST_CASE("images")
{
    CHECK(inline_html("![foo](/url \"title\")") == "<img src=\"/url\" alt=\"foo\" title=\"title\">");
    CHECK(inline_html("![foo *bar*](train.jpg)") == "<img src=\"train.jpg\" alt=\"foo bar\">");
    CHECK(inline_html("![foo ![bar](/url)](/url2)") == "<img src=\"/url2\" alt=\"foo bar\">");
    CHECK(
        inline_html("[![logo](logo.svg)](https://example.com)")
        == "<a href=\"https://example.com\"><img src=\"logo.svg\" alt=\"logo\"></a>");
    CHECK(inline_html("!not an image") == "!not an image");
}

TEST_CASE("URI autolinks")
{
    CHECK(inline_html("<javascript:alert(1)>") == "javascript:alert(1)");
    CHECK(inline_html("<http://foo.bar.baz>") == "<a href=\"http://foo.bar.baz\">http://foo.bar.baz</a>");
    CHECK(
        inline_html("<https://x.org/a?b=c&d>")
        == "<a href=\"https://x.org/a?b=c&amp;d\">https://x.org/a?b=c&amp;d</a>");
    CHECK(inline_html("<http://foo.bar/baz bim>") == "&lt;http://foo.bar/baz bim&gt;");
    CHECK(inline_html("<m:abc>") == "&lt;m:abc&gt;");
    CHECK(inline_html("a < b") == "a &lt; b");
}
