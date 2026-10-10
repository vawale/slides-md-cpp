#pragma once

#include <string>
#include <string_view>

namespace slides_md::cli
{

    // Web assets compiled into the binary (C++26 #embed), so the CLI needs no
    // files next to it.
    [[nodiscard]] std::string theme_css();
    [[nodiscard]] std::string presenter_js();

    // SHA-256 of the embedded files (see cmake/WebAssetsHash.cmake).
    [[nodiscard]] std::string_view web_assets_hash();

} // namespace slides_md::cli
