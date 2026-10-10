#include "core/slide_splitter.hpp"

namespace revealcpp
{
    namespace
    {

        constexpr std::string_view whitespace = " \t\r";

        std::string_view trim(std::string_view s)
        {
            const auto first = s.find_first_not_of(whitespace);
            if(first == std::string_view::npos)
            {
                return {};
            }
            const auto last = s.find_last_not_of(whitespace);
            return s.substr(first, last - first + 1);
        }

        bool is_fence(std::string_view trimmed_line)
        {
            return trimmed_line.starts_with("```") || trimmed_line.starts_with("~~~");
        }

    } // namespace

    std::vector<std::string_view> split_slides(std::string_view deck)
    {
        std::vector<std::string_view> slides;
        std::size_t slide_begin = 0;
        std::size_t line_begin = 0;
        bool in_fence = false;

        while(line_begin < deck.size())
        {
            auto line_end = deck.find('\n', line_begin);
            if(line_end == std::string_view::npos)
            {
                line_end = deck.size();
            }
            const auto line = trim(deck.substr(line_begin, line_end - line_begin));

            if(is_fence(line))
            {
                in_fence = !in_fence;
            }
            else if(!in_fence && line == "---")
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

} // namespace revealcpp
