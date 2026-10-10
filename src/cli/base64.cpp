#include "cli/base64.hpp"

#include <cstdint>

namespace slides_md::cli
{

    std::string base64_encode(std::string_view bytes)
    {
        constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        constexpr std::uint32_t six_bits = 0x3f;

        const auto byte_at = [&](std::size_t i) -> std::uint32_t {
            return i < bytes.size() ? static_cast<unsigned char>(bytes[i]) : 0U;
        };

        std::string out;
        out.reserve((bytes.size() + 2) / 3 * 4);
        for(std::size_t i = 0; i < bytes.size(); i += 3)
        {
            // Pack three bytes into 24 bits, emit four 6-bit characters.
            const auto group = (byte_at(i) << 16U) | (byte_at(i + 1) << 8U) | byte_at(i + 2);
            const auto remaining = bytes.size() - i;
            out += alphabet[(group >> 18U) & six_bits];
            out += alphabet[(group >> 12U) & six_bits];
            out += remaining > 1 ? alphabet[(group >> 6U) & six_bits] : '=';
            out += remaining > 2 ? alphabet[group & six_bits] : '=';
        }
        return out;
    }

} // namespace slides_md::cli
