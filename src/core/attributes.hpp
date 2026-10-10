#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace slides_md
{

    using Attributes = std::vector<std::pair<std::string, std::string>>;

    // Parses `key=value key2="quoted value" flag` (as in a fence info string
    // after the language word). A bare key has an empty value.
    [[nodiscard]] Attributes parse_attributes(std::string_view text);

    [[nodiscard]] std::optional<std::string_view> find_attribute(const Attributes &attributes, std::string_view key);

} // namespace slides_md
