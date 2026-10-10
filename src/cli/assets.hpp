#pragma once

#include <string>

namespace slides_md::cli
{

    // Web assets compiled into the binary (C++26 #embed), so the CLI needs no
    // files next to it.
    [[nodiscard]] std::string theme_css();
    [[nodiscard]] std::string presenter_js();

} // namespace slides_md::cli
