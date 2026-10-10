#include "cli/assets.hpp"

#include "web_assets_hash.hpp"

#include <string>

namespace slides_md::cli
{
    namespace
    {

// #embed is standard in C++26; clang still reports it as an extension.
#ifdef __clang__
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wc23-extensions"
#endif

        constexpr unsigned char theme_css_data[] = {
#embed "../../web/theme.css"
        };

        constexpr unsigned char presenter_js_data[] = {
#embed "../../web/presenter.js"
        };

#ifdef __clang__
#    pragma clang diagnostic pop
#endif

        template<std::size_t size>
        std::string to_string(const unsigned char (&bytes)[size])
        {
            std::string text;
            text.reserve(size);
            for(const unsigned char byte : bytes)
            {
                text += static_cast<char>(byte);
            }
            return text;
        }

    } // namespace

    std::string theme_css()
    {
        return to_string(theme_css_data);
    }

    std::string presenter_js()
    {
        return to_string(presenter_js_data);
    }

    std::string_view web_assets_hash()
    {
        // Using the hash in code (not just defining it) keeps it in the
        // preprocessed source, which is what ccache's fallback mode hashes.
        return SLIDES_MD_WEB_ASSETS_HASH;
    }

} // namespace slides_md::cli
