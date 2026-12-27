#include "core/slide_splitter.hpp"

#include "core/fence.hpp"
#include "core/text.hpp"

#include <algorithm>
#include <array>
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

    std::vector<std::size_t> slide_start_lines(std::string_view deck)
    {
        std::vector<std::size_t> lines;
        std::size_t line = 0;
        for(const auto slide : split_slides(deck))
        {
            lines.push_back(line);
            // Every slide but the last ends with a newline and is followed by
            // its separator line.
            line += static_cast<std::size_t>(std::ranges::count(slide, '\n')) + 1;
        }
        return lines;
    }

    namespace
    {

        // Length of a "Note:"/"Notes:" marker at the start of `line`
        // (including indentation and the colon), or 0 if there is none.
        std::size_t notes_marker_length(std::string_view line)
        {
            const auto indent = line.find_first_not_of(' ');
            if(indent > 3) // also catches npos (a blank line)
            {
                return 0;
            }
            const auto text = line.substr(indent);
            constexpr std::array<std::string_view, 2> markers{ "notes:", "note:" };
            for(const auto marker : markers)
            {
                if(text.size() >= marker.size()
                   && std::ranges::equal(text.substr(0, marker.size()), marker, [](char a, char b) {
                          return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
                      }))
                {
                    return indent + marker.size();
                }
            }
            return 0;
        }

    } // namespace

    SlideParts split_notes(std::string_view slide)
    {
        std::size_t line_begin = 0;
        std::optional<Fence> open_fence;
        while(line_begin < slide.size())
        {
            auto line_end = slide.find('\n', line_begin);
            if(line_end == std::string_view::npos)
            {
                line_end = slide.size();
            }
            const auto line = slide.substr(line_begin, line_end - line_begin);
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
            else if(const auto marker = notes_marker_length(line); marker > 0)
            {
                return {
                    .content = slide.substr(0, line_begin),
                    .notes = trim_start(slide.substr(line_begin + marker)),
                };
            }
            line_begin = line_end + 1;
        }
        return { .content = slide, .notes = {} };
    }

} // namespace slides_md
