#pragma once

#include <span>
#include <string>

namespace slides_md::cli
{

    struct PresentationOptions
    {
        std::string title;
    };

    // Wraps rendered slide fragments into a complete HTML page with the theme
    // and presenter script inlined. Only highlight.js is loaded from a CDN.
    [[nodiscard]] std::string build_presentation(
        std::span<const std::string> slides,
        const PresentationOptions &options);

} // namespace slides_md::cli
