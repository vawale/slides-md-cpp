#include "core/html_renderer.hpp"

#include "core/block_parser.hpp"
#include "core/slide_splitter.hpp"
#include "core/text.hpp"

#include <format>
#include <ranges>

namespace slides_md
{
    namespace
    {

        void render_inlines(const Inlines &nodes, std::string &out);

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
        for(const auto &block : document.blocks)
        {
            render_block(block, out);
        }
        return out;
    }

    std::string render_slide(std::string_view slide_markdown)
    {
        return render_html(parse_document(slide_markdown));
    }

    std::vector<std::string> render_deck(std::string_view deck_markdown)
    {
        return split_slides(deck_markdown) | std::views::transform(render_slide) | std::ranges::to<std::vector>();
    }

} // namespace slides_md
