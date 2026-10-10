#include "core/attributes.hpp"

#include <algorithm>

namespace slides_md
{
    namespace
    {

        constexpr bool is_space(char c)
        {
            return c == ' ' || c == '\t';
        }

    } // namespace

    Attributes parse_attributes(std::string_view text)
    {
        Attributes attributes;
        std::size_t pos = 0;
        const auto skip_spaces = [&] {
            while(pos < text.size() && is_space(text[pos]))
            {
                ++pos;
            }
        };

        skip_spaces();
        while(pos < text.size())
        {
            const auto key_begin = pos;
            while(pos < text.size() && !is_space(text[pos]) && text[pos] != '=')
            {
                ++pos;
            }
            std::string key{ text.substr(key_begin, pos - key_begin) };
            std::string value;
            if(pos < text.size() && text[pos] == '=')
            {
                ++pos;
                const char quote = pos < text.size() ? text[pos] : '\0';
                if(quote == '"' || quote == '\'')
                {
                    const auto closing = text.find(quote, pos + 1);
                    const auto end = closing == std::string_view::npos ? text.size() : closing;
                    value = text.substr(pos + 1, end - pos - 1);
                    pos = closing == std::string_view::npos ? text.size() : closing + 1;
                }
                else
                {
                    const auto value_begin = pos;
                    while(pos < text.size() && !is_space(text[pos]))
                    {
                        ++pos;
                    }
                    value = text.substr(value_begin, pos - value_begin);
                }
            }
            if(!key.empty())
            {
                attributes.emplace_back(std::move(key), std::move(value));
            }
            skip_spaces();
        }
        return attributes;
    }

    std::optional<std::string_view> find_attribute(const Attributes &attributes, std::string_view key)
    {
        const auto match = std::ranges::find(attributes, key, &Attributes::value_type::first);
        if(match == attributes.end())
        {
            return std::nullopt;
        }
        return match->second;
    }

} // namespace slides_md
