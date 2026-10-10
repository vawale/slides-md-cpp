#pragma once

#include <string>
#include <string_view>

namespace slides_md::cli
{

    // Standard base64 (RFC 4648) with '=' padding.
    [[nodiscard]] std::string base64_encode(std::string_view bytes);

} // namespace slides_md::cli
