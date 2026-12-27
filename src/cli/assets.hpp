#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace slides_md::cli
{

    // Web assets compiled into the binary (C++26 #embed), so the CLI needs no
    // files next to it.
    [[nodiscard]] std::string theme_css();
    [[nodiscard]] std::string presenter_js();

    // highlight.js with its common languages and CMake, and its color theme.
    [[nodiscard]] std::string highlight_js();
    [[nodiscard]] std::string highlight_css();

    // The C++ WebGL2 point cloud renderer (an ES module with the .wasm inlined),
    // if this build includes it (CMake: SLIDES_MD_CLI_RENDERERS).
    [[nodiscard]] std::optional<std::string> webgl2_renderer_js();

    // Point cloud renderers this build can put in a presentation, the
    // preferred one first.
    [[nodiscard]] std::span<const std::string_view> available_renderers();

    // SHA-256 of the embedded files (see cmake/WebAssetsHash.cmake).
    [[nodiscard]] std::string_view web_assets_hash();

} // namespace slides_md::cli
