#pragma once

#include "core/attributes.hpp"

#include <cstddef>
#include <string>
#include <variant>
#include <vector>

// Markdown abstract syntax tree. Nodes are plain aggregates held in
// std::variant; recursion goes through std::vector, which permits
// incomplete element types.
namespace slides_md
{

    // ---- Inline nodes ----

    struct Text
    {
        std::string text;
    };

    struct CodeSpan
    {
        std::string code;
    };

    struct SoftBreak
    {};

    struct HardBreak
    {};

    struct Emphasis;
    struct Strong;
    struct Link;
    struct Image;

    using Inline = std::variant<Text, CodeSpan, SoftBreak, HardBreak, Emphasis, Strong, Link, Image>;
    using Inlines = std::vector<Inline>;

    struct Emphasis
    {
        Inlines children;
    };

    struct Strong
    {
        Inlines children;
    };

    struct Link
    {
        std::string destination;
        std::string title; // empty if none
        Inlines children;
    };

    struct Image
    {
        std::string source;
        std::string title; // empty if none
        Inlines alt;       // rendered as plain text in the alt attribute
    };

    // ---- Block nodes ----

    struct Heading
    {
        std::size_t level; // 1..6
        Inlines content;
    };

    struct Paragraph
    {
        Inlines content;
    };

    struct CodeBlock
    {
        std::string language; // first word of the info string; empty if none
        std::string info;     // full info string, kept for future attributes/widgets
        std::string code;     // raw content, each line terminated by '\n'
    };

    enum class Alignment
    {
        none,
        left,
        center,
        right,
    };

    // GFM table. Every row has exactly one cell per column.
    struct Table
    {
        std::vector<Alignment> alignments;
        std::vector<Inlines> header;
        std::vector<std::vector<Inlines>> rows;
    };

    // Interactive element written as a fenced block, e.g.
    //   ```pointcloud src="scan.ply" point-size=2
    //   ```
    // Rendered as a placeholder that presenter.js brings to life.
    struct Widget
    {
        std::string kind; // e.g. "pointcloud"
        Attributes attributes;
    };

    struct BlockQuote;
    struct List;

    using Block = std::variant<Heading, Paragraph, CodeBlock, Table, Widget, BlockQuote, List>;
    using Blocks = std::vector<Block>;

    struct BlockQuote
    {
        Blocks children;
    };

    struct ListItem
    {
        Blocks children;
    };

    struct List
    {
        bool ordered;
        std::size_t start; // first number of an ordered list
        // A tight list has no blank lines between items or their blocks; its
        // paragraphs render without <p> tags.
        bool tight;
        std::vector<ListItem> items;
    };

    struct Document
    {
        Blocks blocks;
    };

} // namespace slides_md
