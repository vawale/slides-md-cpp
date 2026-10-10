#include "core/html_renderer.hpp"
#include "core/line_cursor.hpp"

#include <doctest/doctest.h>

using slides_md::render_slide;

// ---- Blockquotes ----

TEST_CASE("blockquote with heading and paragraph")
{
    CHECK(render_slide("> # Foo\n> bar\n> baz") == "<blockquote>\n<h1>Foo</h1>\n<p>bar\nbaz</p>\n</blockquote>\n");
    CHECK(render_slide("># Foo\n>bar\n> baz") == "<blockquote>\n<h1>Foo</h1>\n<p>bar\nbaz</p>\n</blockquote>\n");
}

TEST_CASE("lazy paragraph continuation in a blockquote")
{
    CHECK(render_slide("> bar\nbaz\n> foo") == "<blockquote>\n<p>bar\nbaz\nfoo</p>\n</blockquote>\n");
}

TEST_CASE("blank line separates blockquotes")
{
    CHECK(
        render_slide("> foo\n\n> bar")
        == "<blockquote>\n<p>foo</p>\n</blockquote>\n<blockquote>\n<p>bar</p>\n</blockquote>\n");
    CHECK(render_slide("> foo\n>\n> bar") == "<blockquote>\n<p>foo</p>\n<p>bar</p>\n</blockquote>\n");
}

TEST_CASE("lazy continuation does not apply to fences")
{
    CHECK(
        render_slide("> ```\nfoo\n```")
        == "<blockquote>\n<pre><code></code></pre>\n</blockquote>\n<p>foo</p>\n<pre><code></code></pre>\n");
}

TEST_CASE("nested blockquotes and code inside a quote")
{
    CHECK(
        render_slide("> > > foo\nbar")
        == "<blockquote>\n<blockquote>\n<blockquote>\n<p>foo\nbar</p>\n</blockquote>\n</blockquote>\n</blockquote>\n");
    CHECK(
        render_slide("> ```cpp\n> int x;\n> ```")
        == "<blockquote>\n<pre><code class=\"language-cpp\">int x;\n</code></pre>\n</blockquote>\n");
}

// ---- Lists ----

TEST_CASE("bullet lists and changing the bullet starts a new list")
{
    CHECK(
        render_slide("- foo\n- bar\n+ baz") == "<ul>\n<li>foo</li>\n<li>bar</li>\n</ul>\n<ul>\n<li>baz</li>\n</ul>\n");
}

TEST_CASE("ordered lists keep their start number")
{
    CHECK(
        render_slide("1. foo\n2. bar\n3) baz")
        == "<ol>\n<li>foo</li>\n<li>bar</li>\n</ol>\n<ol start=\"3\">\n<li>baz</li>\n</ol>\n");
    CHECK(render_slide("003. ok") == "<ol start=\"3\">\n<li>ok</li>\n</ol>\n");
    CHECK(render_slide("1234567890. not ok") == "<p>1234567890. not ok</p>\n");
}

TEST_CASE("marker needs a following space")
{
    CHECK(render_slide("-one\n\n2.two") == "<p>-one</p>\n<p>2.two</p>\n");
    CHECK(render_slide("*emphasis*") == "<p><em>emphasis</em></p>\n");
}

TEST_CASE("list items interrupt paragraphs only in some cases")
{
    CHECK(render_slide("Foo\n- bar\n- baz") == "<p>Foo</p>\n<ul>\n<li>bar</li>\n<li>baz</li>\n</ul>\n");
    CHECK(
        render_slide("The number of windows in my house is\n14.  The number of doors is 6.")
        == "<p>The number of windows in my house is\n14.  The number of doors is 6.</p>\n");
    CHECK(render_slide("Foo\n1. bar") == "<p>Foo</p>\n<ol>\n<li>bar</li>\n</ol>\n");
}

TEST_CASE("blank lines make a list loose")
{
    CHECK(
        render_slide("- foo\n\n- bar\n\n\n- baz")
        == "<ul>\n<li>\n<p>foo</p>\n</li>\n<li>\n<p>bar</p>\n</li>\n<li>\n<p>baz</p>\n</li>\n</ul>\n");
    CHECK(
        render_slide("- a\n- b\n\n  c\n- d")
        == "<ul>\n<li>\n<p>a</p>\n</li>\n<li>\n<p>b</p>\n<p>c</p>\n</li>\n<li>\n<p>d</p>\n</li>\n</ul>\n");
    CHECK(render_slide("- a\n- b\n\n") == "<ul>\n<li>a</li>\n<li>b</li>\n</ul>\n");
}

TEST_CASE("blank lines in nested lists only loosen the inner list")
{
    CHECK(
        render_slide("- foo\n  - bar\n    - baz\n\n\n      bim")
        == "<ul>\n<li>foo\n<ul>\n<li>bar\n<ul>\n<li>\n<p>baz</p>\n<p>bim</p>\n</li>\n</ul>\n</li>\n</ul>\n</li>\n</ul>\n");
    CHECK(
        render_slide("- a\n  - b\n\n  - c\n- d")
        == "<ul>\n<li>a\n<ul>\n<li>\n<p>b</p>\n</li>\n<li>\n<p>c</p>\n</li>\n</ul>\n</li>\n<li>d</li>\n</ul>\n");
}

TEST_CASE("list item content indentation")
{
    CHECK(render_slide("- one\n\n two") == "<ul>\n<li>one</li>\n</ul>\n<p>two</p>\n");
    CHECK(render_slide("- one\n\n  two") == "<ul>\n<li>\n<p>one</p>\n<p>two</p>\n</li>\n</ul>\n");
    CHECK(
        render_slide("1.  A paragraph\n    with two lines.") == "<ol>\n<li>A paragraph\nwith two lines.</li>\n</ol>\n");
}

TEST_CASE("list items containing code and quotes")
{
    CHECK(
        render_slide("- a\n- ```\n  b\n  ```\n- c")
        == "<ul>\n<li>a</li>\n<li>\n<pre><code>b\n</code></pre>\n</li>\n<li>c</li>\n</ul>\n");
    CHECK(
        render_slide("> 1. > Blockquote\ncontinued here.")
        == "<blockquote>\n<ol>\n<li>\n<blockquote>\n<p>Blockquote\ncontinued here.</p>\n</blockquote>\n</li>\n</ol>\n"
           "</blockquote>\n");
}

TEST_CASE("items starting with a blank line")
{
    CHECK(
        render_slide("-\n  foo\n-\n  ```\n  bar\n  ```")
        == "<ul>\n<li>foo</li>\n<li>\n<pre><code>bar\n</code></pre>\n</li>\n</ul>\n");
    CHECK(render_slide("-\n\n  foo") == "<ul>\n<li></li>\n</ul>\n<p>foo</p>\n");
    CHECK(render_slide("- foo\n-\n- bar") == "<ul>\n<li>foo</li>\n<li></li>\n<li>bar</li>\n</ul>\n");
}

TEST_CASE("inline formatting inside list items")
{
    CHECK(
        render_slide("- **bold** and [link](x)")
        == "<ul>\n<li><strong>bold</strong> and <a href=\"x\">link</a></li>\n</ul>\n");
}

// ---- Tabs ----

TEST_CASE("tabs after markers")
{
    CHECK(render_slide("-\tfoo") == "<ul>\n<li>foo</li>\n</ul>\n");
    CHECK(render_slide(">\tfoo") == "<blockquote>\n<p>foo</p>\n</blockquote>\n");
    CHECK(render_slide("- foo\n\n\tbar") == "<ul>\n<li>\n<p>foo</p>\n<p>bar</p>\n</li>\n</ul>\n");
}

TEST_CASE("LineCursor splits tabs into virtual spaces")
{
    slides_md::LineCursor cursor{ " \tx" }; // tab at column 1 spans 3 columns
    CHECK(cursor.indent() == 4);
    cursor.skip_columns(2);
    CHECK(cursor.indent() == 2);
    CHECK(cursor.rest() == "  x");
    cursor.skip_indent();
    CHECK(cursor.rest() == "x");
}
