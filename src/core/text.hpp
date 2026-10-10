#pragma once

#include <string_view>
#include <vector>

namespace revealcpp
{

    inline constexpr std::string_view whitespace = " \t\r";

    [[nodiscard]] constexpr std::string_view trim_start(std::string_view s)
    {
        const auto first = s.find_first_not_of(whitespace);
        return first == std::string_view::npos ? std::string_view{} : s.substr(first);
    }

    [[nodiscard]] constexpr std::string_view trim_end(std::string_view s)
    {
        const auto last = s.find_last_not_of(whitespace);
        return last == std::string_view::npos ? std::string_view{} : s.substr(0, last + 1);
    }

    [[nodiscard]] constexpr std::string_view trim(std::string_view s)
    {
        return trim_end(trim_start(s));
    }

    [[nodiscard]] constexpr bool is_blank(std::string_view s)
    {
        return trim(s).empty();
    }

    // Splits text into lines on '\n', dropping a trailing '\r' from each line.
    // A final newline does not produce an extra empty line.
    [[nodiscard]] inline std::vector<std::string_view> split_lines(std::string_view text)
    {
        std::vector<std::string_view> lines;
        std::size_t begin = 0;
        while(begin < text.size())
        {
            auto end = text.find('\n', begin);
            if(end == std::string_view::npos)
            {
                end = text.size();
            }
            auto line = text.substr(begin, end - begin);
            if(line.ends_with('\r'))
            {
                line.remove_suffix(1);
            }
            lines.push_back(line);
            begin = end + 1;
        }
        return lines;
    }

    // Provides the classic "overloaded lambdas" helper for std::visit.
    template<typename... Callables>
    struct Overloaded : Callables...
    {
        using Callables::operator()...;
    };

} // namespace revealcpp
