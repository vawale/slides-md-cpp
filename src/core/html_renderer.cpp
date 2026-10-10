#include "core/html_renderer.hpp"

#include "core/slide_splitter.hpp"

#include <ranges>

namespace revealcpp
{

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

    std::string render_slide(std::string_view slide_markdown)
    {
        return "<pre>" + escape_html(slide_markdown) + "</pre>";
    }

    std::vector<std::string> render_deck(std::string_view deck_markdown)
    {
        return split_slides(deck_markdown) | std::views::transform(render_slide) | std::ranges::to<std::vector>();
    }

} // namespace revealcpp
