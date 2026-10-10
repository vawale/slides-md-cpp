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
