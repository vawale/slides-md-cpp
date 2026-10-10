#include "core/html_renderer.hpp"
#include "core/table.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using slides_md::Alignment;
using slides_md::render_slide;

TEST_CASE("split_table_row")
{
    using Cells = std::vector<std::string>;
    CHECK(slides_md::split_table_row("| a | b |") == Cells{ "a", "b" });
    CHECK(slides_md::split_table_row("a | b") == Cells{ "a", "b" });
    CHECK(slides_md::split_table_row("| a |  |") == Cells{ "a", "" });
    CHECK(slides_md::split_table_row(R"(| a \| b | c |)") == Cells{ "a | b", "c" });
}

TEST_CASE("parse_delimiter_row")
{
    using Alignments = std::vector<Alignment>;
    CHECK(
        slides_md::parse_delimiter_row("| --- | :-- | :-: | --: |")
        == Alignments{ Alignment::none, Alignment::left, Alignment::center, Alignment::right });
    CHECK(slides_md::parse_delimiter_row("-|-") == Alignments{ Alignment::none, Alignment::none });
    CHECK_FALSE(slides_md::parse_delimiter_row("---"));
    CHECK_FALSE(slides_md::parse_delimiter_row("| -a- |"));
    CHECK_FALSE(slides_md::parse_delimiter_row("| : |"));
}

TEST_CASE("basic table")
{
    CHECK(
        render_slide("| foo | bar |\n| --- | --- |\n| baz | bim |")
        == "<table>\n<thead>\n<tr>\n<th>foo</th>\n<th>bar</th>\n</tr>\n</thead>\n"
           "<tbody>\n<tr>\n<td>baz</td>\n<td>bim</td>\n</tr>\n</tbody>\n</table>\n");
}

TEST_CASE("column alignment")
{
    CHECK(
        render_slide("| abc | defghi |\n:-: | -----------:\nbar | baz")
        == "<table>\n<thead>\n<tr>\n<th align=\"center\">abc</th>\n<th align=\"right\">defghi</th>\n</tr>\n"
           "</thead>\n<tbody>\n<tr>\n<td align=\"center\">bar</td>\n<td align=\"right\">baz</td>\n</tr>\n"
           "</tbody>\n</table>\n");
}

TEST_CASE("escaped pipes and inline formatting in cells")
{
    CHECK(
        render_slide("| f\\|oo  |\n| ------ |\n| b `\\|` az |\n| b **\\|** im |")
        == "<table>\n<thead>\n<tr>\n<th>f|oo</th>\n</tr>\n</thead>\n<tbody>\n"
           "<tr>\n<td>b <code>|</code> az</td>\n</tr>\n<tr>\n<td>b <strong>|</strong> im</td>\n</tr>\n"
           "</tbody>\n</table>\n");
}

TEST_CASE("table ends at a blank line or another block")
{
    CHECK(
        render_slide("| abc | def |\n| --- | --- |\n| bar | baz |\nbar\n\nbar")
        == "<table>\n<thead>\n<tr>\n<th>abc</th>\n<th>def</th>\n</tr>\n</thead>\n<tbody>\n"
           "<tr>\n<td>bar</td>\n<td>baz</td>\n</tr>\n<tr>\n<td>bar</td>\n<td></td>\n</tr>\n"
           "</tbody>\n</table>\n<p>bar</p>\n");
    CHECK(
        render_slide("| abc | def |\n| --- | --- |\n| bar | baz |\n> bar")
        == "<table>\n<thead>\n<tr>\n<th>abc</th>\n<th>def</th>\n</tr>\n</thead>\n<tbody>\n"
           "<tr>\n<td>bar</td>\n<td>baz</td>\n</tr>\n</tbody>\n</table>\n<blockquote>\n<p>bar</p>\n</blockquote>\n");
}

TEST_CASE("header and delimiter cell counts must match")
{
    CHECK(render_slide("| abc | def |\n| --- |\n| bar |") == "<p>| abc | def |\n| --- |\n| bar |</p>\n");
}

TEST_CASE("missing cells are empty and extra cells are dropped")
{
    CHECK(
        render_slide("| abc | def |\n| --- | --- |\n| bar |\n| bar | baz | boo |")
        == "<table>\n<thead>\n<tr>\n<th>abc</th>\n<th>def</th>\n</tr>\n</thead>\n<tbody>\n"
           "<tr>\n<td>bar</td>\n<td></td>\n</tr>\n<tr>\n<td>bar</td>\n<td>baz</td>\n</tr>\n"
           "</tbody>\n</table>\n");
}

TEST_CASE("table without body rows has no tbody")
{
    CHECK(
        render_slide("| abc | def |\n| --- | --- |")
        == "<table>\n<thead>\n<tr>\n<th>abc</th>\n<th>def</th>\n</tr>\n</thead>\n</table>\n");
}

TEST_CASE("earlier paragraph lines stay a paragraph")
{
    CHECK(
        render_slide("intro\n| a |\n| - |")
        == "<p>intro</p>\n<table>\n<thead>\n<tr>\n<th>a</th>\n</tr>\n</thead>\n</table>\n");
}

TEST_CASE("tables inside containers")
{
    CHECK(
        render_slide("> | a |\n> | - |\n> | b |")
        == "<blockquote>\n<table>\n<thead>\n<tr>\n<th>a</th>\n</tr>\n</thead>\n<tbody>\n"
           "<tr>\n<td>b</td>\n</tr>\n</tbody>\n</table>\n</blockquote>\n");
}
