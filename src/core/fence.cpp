#include "core/fence.hpp"

#include "core/text.hpp"

namespace slides_md
{
    namespace
    {

        constexpr std::size_t max_indent = 3;
        constexpr std::size_t min_fence_length = 3;

        std::size_t run_length(std::string_view text, char c)
        {
            return std::min(text.find_first_not_of(c), text.size());
        }

    } // namespace

    std::optional<Fence> parse_fence_opening(std::string_view line)
    {
        const auto indent = line.find_first_not_of(' ');
        if(indent > max_indent) // also covers npos (blank line)
        {
            return std::nullopt;
        }
        const auto rest = line.substr(indent);
        const char character = rest.front();
        if(character != '`' && character != '~')
        {
            return std::nullopt;
        }
        const auto length = run_length(rest, character);
        if(length < min_fence_length)
        {
            return std::nullopt;
        }
        const auto info = trim(rest.substr(length));
        if(character == '`' && info.contains('`'))
        {
            return std::nullopt;
        }
        return Fence{ .character = character, .length = length, .indent = indent, .info = info };
    }

    bool is_fence_closing(std::string_view line, const Fence &opening)
    {
        const auto indent = line.find_first_not_of(' ');
        if(indent > max_indent)
        {
            return false;
        }
        const auto rest = line.substr(indent);
        const auto length = run_length(rest, opening.character);
        return length >= opening.length && is_blank(rest.substr(length));
    }

} // namespace slides_md
