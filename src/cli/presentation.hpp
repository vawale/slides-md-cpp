#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace slides_md::cli
{

    struct PresentationOptions
    {
        std::string title;
        std::string renderer = "threejs"; // default point cloud renderer
        // ES module source of the C++ WebGL2 renderer, embedded if set.
        std::optional<std::string> webgl2_module;
    };

    // Whether rendered slides use `renderer` for a point cloud, given the
    // deck's default renderer.
    [[nodiscard]] bool
    uses_renderer(std::span<const std::string> slides, std::string_view renderer, std::string_view default_renderer);

    // Wraps rendered slide fragments into a complete HTML page with the theme
    // and presenter script inlined. Only highlight.js is loaded from a CDN.
    [[nodiscard]] std::string build_presentation(
        std::span<const std::string> slides,
        const PresentationOptions &options);

} // namespace slides_md::cli
