#include "core/slide_splitter.hpp"

#include "core/fence.hpp"
#include "core/text.hpp"

#include <optional>

namespace slides_md
{
    std::vector<std::string_view> split_slides(std::string_view deck)
    {
        std::vector<std::string_view> slides;
        std::size_t slide_begin = 0;
        std::size_t line_begin = 0;
        std::optional<Fence> open_fence;

        while(line_begin < deck.size())
        {
            auto line_end = deck.find('\n', line_begin);
            if(line_end == std::string_view::npos)
            {
                line_end = deck.size();
            }
            const auto line = deck.substr(line_begin, line_end - line_begin);

            if(open_fence)
            {
                if(is_fence_closing(line, *open_fence))
                {
                    open_fence.reset();
                }
            }
            else if(const auto fence = parse_fence_opening(line))
            {
                open_fence = fence;
            }
            else if(trim(line) == "---")
            {
                slides.push_back(deck.substr(slide_begin, line_begin - slide_begin));
                slide_begin = line_end + 1;
            }
            line_begin = line_end + 1;
        }

        if(slide_begin < deck.size())
        {
            slides.push_back(deck.substr(slide_begin));
        }
        return slides;
    }

} // namespace slides_md
