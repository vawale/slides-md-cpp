#pragma once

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

    using Inline = std::variant<Text, CodeSpan, SoftBreak, HardBreak, Emphasis, Strong>;
    using Inlines = std::vector<Inline>;

    struct Emphasis
    {
        Inlines children;
    };

    struct Strong
    {
        Inlines children;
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

    using Block = std::variant<Heading, Paragraph, CodeBlock>;

    struct Document
    {
        std::vector<Block> blocks;
    };

} // namespace slides_md
