#include "cli/assets.hpp"

#include "web_assets_hash.hpp"

#include <array>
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

        constexpr unsigned char highlight_js_data[] = {
#embed "../../third_party/highlight.js/highlight.min.js"
        };

        constexpr unsigned char highlight_cmake_js_data[] = {
#embed "../../third_party/highlight.js/cmake.min.js"
        };

        constexpr unsigned char highlight_css_data[] = {
#embed "../../third_party/highlight.js/github-dark.min.css"
        };

#if SLIDES_MD_WITH_WEBGL2
        // Found through --embed-dir: it is a build output, not a source file.
        constexpr unsigned char webgl2_renderer_js_data[] = {
#    embed "slides_md_webgl2.js"
        };
#endif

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

    std::string highlight_js()
    {
        return to_string(highlight_js_data) + "\n" + to_string(highlight_cmake_js_data);
    }

    std::string highlight_css()
    {
        return to_string(highlight_css_data);
    }

    std::optional<std::string> webgl2_renderer_js()
    {
#if SLIDES_MD_WITH_WEBGL2
        return to_string(webgl2_renderer_js_data);
#else
        return std::nullopt;
#endif
    }

    std::span<const std::string_view> available_renderers()
    {
#if SLIDES_MD_WITH_WEBGL2
        static constexpr std::array<std::string_view, 2> renderers{ "webgl2", "threejs" };
#else
        static constexpr std::array<std::string_view, 1> renderers{ "threejs" };
#endif
        return renderers;
    }

    std::string_view web_assets_hash()
    {
        // Using the hash in code (not just defining it) keeps it in the
        // preprocessed source, which is what ccache's fallback mode hashes.
        return SLIDES_MD_WEB_ASSETS_HASH;
    }

} // namespace slides_md::cli
