#include "core/html_renderer.hpp"

#include "core/block_parser.hpp"
#include "core/slide_splitter.hpp"
#include "core/text.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <string>
#include <string_view>

namespace slides_md
{
    namespace
    {

        void render_inlines(const Inlines &nodes, std::string &out);

        // Plain-text content of inlines, used for image alt attributes.
        void render_plain_text(const Inlines &nodes, std::string &out)
        {
            for(const auto &node : nodes)
            {
                std::visit(
                    Overloaded{
                        [&](const Text &text) { out += text.text; },
                        [&](const CodeSpan &code) { out += code.code; },
                        [&](const SoftBreak &) { out += ' '; },
                        [&](const HardBreak &) { out += ' '; },
                        [&](const Emphasis &emphasis) { render_plain_text(emphasis.children, out); },
                        [&](const Strong &strong) { render_plain_text(strong.children, out); },
                        [&](const Link &link) { render_plain_text(link.children, out); },
                        [&](const Image &image) { render_plain_text(image.alt, out); },
                    },
                    node);
            }
        }

        std::string title_attribute(const std::string &title)
        {
            return title.empty() ? std::string{} : std::format(R"( title="{}")", escape_html(title));
        }

        // Whether following a link to `url` could run a script in the page.
        // Browsers ignore case, and some whitespace and control characters.
        bool is_script_url(std::string_view url)
        {
            std::string normalized;
            for(const char c : url)
            {
                if(static_cast<unsigned char>(c) > ' ')
                {
                    normalized += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
                }
            }
            constexpr std::array<std::string_view, 3> schemes{ "javascript:", "vbscript:", "data:" };
            return std::ranges::any_of(schemes, [&](auto scheme) { return normalized.starts_with(scheme); });
        }

        void render_inline(const Inline &node, std::string &out)
        {
            std::visit(
                Overloaded{
                    [&](const Text &text) { out += escape_html(text.text); },
                    [&](const CodeSpan &code) { out += std::format("<code>{}</code>", escape_html(code.code)); },
                    [&](const SoftBreak &) { out += '\n'; },
                    [&](const HardBreak &) { out += "<br>\n"; },
                    [&](const Emphasis &emphasis) {
                        out += "<em>";
                        render_inlines(emphasis.children, out);
                        out += "</em>";
                    },
                    [&](const Strong &strong) {
                        out += "<strong>";
                        render_inlines(strong.children, out);
                        out += "</strong>";
                    },
                    [&](const Link &link) {
                        if(is_script_url(link.destination))
                        {
                            render_inlines(link.children, out); // only the text
                            return;
                        }
                        out += std::format(
                            R"(<a href="{}"{}>)", escape_html(link.destination), title_attribute(link.title));
                        render_inlines(link.children, out);
                        out += "</a>";
                    },
                    [&](const Image &image) {
                        std::string alt;
                        render_plain_text(image.alt, alt);
                        out += std::format(
                            R"(<img src="{}" alt="{}"{}>)",
                            escape_html(image.source),
                            escape_html(alt),
                            title_attribute(image.title));
                    },
                },
                node);
        }

        void render_inlines(const Inlines &nodes, std::string &out)
        {
            for(const auto &node : nodes)
            {
                render_inline(node, out);
            }
        }

        void render_block(const Block &block, std::string &out);

        void render_blocks(const Blocks &blocks, std::string &out)
        {
            for(const auto &block : blocks)
            {
                render_block(block, out);
            }
        }

        // In a tight list, paragraphs are rendered without <p>; other blocks
        // start on their own line.
        void render_list_item(const ListItem &item, bool tight, std::string &out)
        {
            out += "<li>";
            for(const auto &block : item.children)
            {
                if(const auto *paragraph = std::get_if<Paragraph>(&block); paragraph != nullptr && tight)
                {
                    render_inlines(paragraph->content, out);
                    continue;
                }
                if(!out.ends_with('\n'))
                {
                    out += '\n';
                }
                render_block(block, out);
            }
            out += "</li>\n";
        }

        std::string_view align_attribute(Alignment alignment)
        {
            switch(alignment)
            {
                case Alignment::left: return R"( align="left")";
                case Alignment::center: return R"( align="center")";
                case Alignment::right: return R"( align="right")";
                case Alignment::none: break;
            }
            return {};
        }

        void
        render_table_row(const Table &table, const std::vector<Inlines> &cells, std::string_view tag, std::string &out)
        {
            out += "<tr>\n";
            for(std::size_t i = 0; i < cells.size(); ++i)
            {
                out += std::format("<{}{}>", tag, align_attribute(table.alignments.at(i)));
                render_inlines(cells.at(i), out);
                out += std::format("</{}>\n", tag);
            }
            out += "</tr>\n";
        }

        void render_block(const Block &block, std::string &out)
        {
            std::visit(
                Overloaded{
                    [&](const Heading &heading) {
                        out += std::format("<h{}>", heading.level);
                        render_inlines(heading.content, out);
                        out += std::format("</h{}>\n", heading.level);
                    },
                    [&](const Paragraph &paragraph) {
                        out += "<p>";
                        render_inlines(paragraph.content, out);
                        out += "</p>\n";
                    },
                    [&](const CodeBlock &code) {
                        // "language-x" is the class highlight.js (and most highlighters) look for.
                        if(code.language.empty())
                        {
                            out += "<pre><code>";
                        }
                        else
                        {
                            out += std::format(R"(<pre><code class="language-{}">)", escape_html(code.language));
                        }
                        out += escape_html(code.code);
                        out += "</code></pre>\n";
                    },
                    [&](const Table &table) {
                        out += "<table>\n<thead>\n";
                        render_table_row(table, table.header, "th", out);
                        out += "</thead>\n";
                        if(!table.rows.empty())
                        {
                            out += "<tbody>\n";
                            for(const auto &row : table.rows)
                            {
                                render_table_row(table, row, "td", out);
                            }
                            out += "</tbody>\n";
                        }
                        out += "</table>\n";
                    },
                    [&](const Widget &widget) {
                        out += std::format(R"(<div class="widget" data-kind="{}")", escape_html(widget.kind));
                        for(const auto &[key, value] : widget.attributes)
                        {
                            // Attribute names come from the deck: keep only safe characters.
                            const bool valid_name = std::ranges::all_of(key, [](char c) {
                                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
                            });
                            if(valid_name)
                            {
                                out += std::format(R"( data-{}="{}")", key, escape_html(value));
                            }
                        }
                        out += "></div>\n";
                    },
                    [&](const BlockQuote &quote) {
                        out += "<blockquote>\n";
                        render_blocks(quote.children, out);
                        out += "</blockquote>\n";
                    },
                    [&](const List &list) {
                        if(!list.ordered)
                        {
                            out += "<ul>\n";
                        }
                        else if(list.start == 1)
                        {
                            out += "<ol>\n";
                        }
                        else
                        {
                            out += std::format("<ol start=\"{}\">\n", list.start);
                        }
                        for(const auto &item : list.items)
                        {
                            render_list_item(item, list.tight, out);
                        }
                        out += list.ordered ? "</ol>\n" : "</ul>\n";
                    },
                },
                block);
        }

    } // namespace

    std::string escape_html(std::string_view text)
    {
        std::string out;
        out.reserve(text.size());
        for(const char c : text)
        {
            switch(c)
            {
                case '&': out += "&amp;"; break;
                case '<': out += "&lt;"; break;
                case '>': out += "&gt;"; break;
                case '"': out += "&quot;"; break;
                case '\'': out += "&#39;"; break;
                default: out += c; break;
            }
        }
        return out;
    }

    std::string render_html(const Document &document)
    {
        std::string out;
        render_blocks(document.blocks, out);
        return out;
    }

    std::string render_slide(std::string_view slide_markdown)
    {
        const auto [content, notes] = split_notes(slide_markdown);
        return render_html(parse_document(content)) + render_notes(notes);
    }

    std::string render_notes(std::string_view notes_markdown)
    {
        if(notes_markdown.find_first_not_of(" \t\r\n") == std::string_view::npos)
        {
            return {};
        }
        return "<aside class=\"notes\">\n" + render_html(parse_document(notes_markdown)) + "</aside>\n";
    }

    std::vector<std::string> render_deck(std::string_view deck_markdown)
    {
        return split_slides(deck_markdown) | std::views::transform(render_slide) | std::ranges::to<std::vector>();
    }

} // namespace slides_md
