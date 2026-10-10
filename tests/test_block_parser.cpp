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

TEST_CASE("fenced code block with language")
{
    CHECK(
        render_slide("```cpp\nint main() {}\n```")
        == "<pre><code class=\"language-cpp\">int main() {}\n</code></pre>\n");
    CHECK(
        render_slide("~~~ python extra words\nx = 1\n~~~")
        == "<pre><code class=\"language-python\">x = 1\n</code></pre>\n");
}

TEST_CASE("fenced code content is literal and escaped")
{
    CHECK(
        render_slide("```\n# not a heading\n*not emphasis* <b>\n\n```")
        == "<pre><code># not a heading\n*not emphasis* &lt;b&gt;\n\n</code></pre>\n");
}

TEST_CASE("closing fence must match character and be at least as long")
{
    CHECK(render_slide("```\naaa\n~~~\n```") == "<pre><code>aaa\n~~~\n</code></pre>\n");
    CHECK(render_slide("````\naaa\n```\n``````") == "<pre><code>aaa\n```\n</code></pre>\n");
    CHECK(render_slide("```\naaa\n``` not closing\n```") == "<pre><code>aaa\n``` not closing\n</code></pre>\n");
}

TEST_CASE("unclosed fence runs to the end of the slide")
{
    CHECK(render_slide("```\naaa\n\nbbb") == "<pre><code>aaa\n\nbbb\n</code></pre>\n");
}

TEST_CASE("fence indentation is removed from content lines")
{
    CHECK(render_slide("  ```\n  aaa\naaa\n    aaa\n  ```") == "<pre><code>aaa\naaa\n  aaa\n</code></pre>\n");
    CHECK(render_slide("    ```\n    aaa") == "<p>```\naaa</p>\n");
}

TEST_CASE("backtick info string cannot contain backticks")
{
    CHECK(render_slide("``` aa ```\nfoo") == "<p><code>aa</code>\nfoo</p>\n");
}

TEST_CASE("fenced code interrupts a paragraph")
{
    CHECK(render_slide("text\n```\ncode\n```\nmore") == "<p>text</p>\n<pre><code>code\n</code></pre>\n<p>more</p>\n");
}

TEST_CASE("code block keeps the full info string")
{
    const auto document = slides_md::parse_document("```cpp title=\"main.cpp\"\n```");
    REQUIRE(document.blocks.size() == 1);
    const auto *code = std::get_if<slides_md::CodeBlock>(&document.blocks.front());
    REQUIRE(code != nullptr);
    CHECK(code->language == "cpp");
    CHECK(code->info == "cpp title=\"main.cpp\"");
    CHECK(code->code.empty());
}

TEST_CASE("pointcloud fences become widgets")
{
    CHECK(
        render_slide("```pointcloud src=\"scan.ply\" point-size=2 Bad_Key=x\n```")
        == "<div class=\"widget\" data-kind=\"pointcloud\" data-src=\"scan.ply\" data-point-size=\"2\"></div>\n");
    CHECK(
        render_slide("```pointcloud src='a\"b.ply'\n```")
        == "<div class=\"widget\" data-kind=\"pointcloud\" data-src=\"a&quot;b.ply\"></div>\n");
    // Other languages stay code blocks.
    CHECK(render_slide("```python src=x\n```") == "<pre><code class=\"language-python\"></code></pre>\n");
}
