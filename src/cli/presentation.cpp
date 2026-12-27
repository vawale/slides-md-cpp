#include "cli/presentation.hpp"

#include "cli/assets.hpp"
#include "cli/base64.hpp"
#include "core/html_renderer.hpp"

#include <algorithm>
#include <format>

namespace slides_md::cli
{

    bool
    uses_renderer(std::span<const std::string> slides, std::string_view renderer, std::string_view default_renderer)
    {
        // Matches the attributes html_renderer writes for a pointcloud fence.
        const auto explicit_choice = std::format("data-renderer=\"{}\"", renderer);
        return std::ranges::any_of(slides, [&](const std::string &slide) {
            if(slide.contains(explicit_choice))
            {
                return true;
            }
            // A point cloud without its own renderer= uses the default.
            return renderer == default_renderer && slide.contains("data-kind=\"pointcloud\"")
                   && !slide.contains("data-renderer=");
        });
    }

    std::string build_presentation(std::span<const std::string> slides, const PresentationOptions &options)
    {
        // Code blocks as html_renderer writes them.
        const auto has_code =
            std::ranges::any_of(slides, [](const std::string &slide) { return slide.contains("<pre><code"); });
        const auto highlighting =
            has_code ? std::format("<style>\n{}</style>\n<script>\n{}</script>\n", highlight_css(), highlight_js())
                     : std::string{};

        std::string html = std::format(
            R"(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="generator" content="slides-md">
<title>{0}</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 viewBox=%220 0 16 16%22%3E%3Crect x=%221%22 y=%223%22 width=%2214%22 height=%2210%22 rx=%221.5%22 fill=%22%2342affa%22/%3E%3C/svg%3E">
{1}<script type="importmap">
{{ "imports": {{
    "three": "https://cdn.jsdelivr.net/npm/three@0.170.0/build/three.module.js",
    "three/addons/": "https://cdn.jsdelivr.net/npm/three@0.170.0/examples/jsm/"
}} }}
</script>
<style>
{2}</style>
</head>
<body>
<div class="viewport">
<div class="deck" id="deck">
)",
            escape_html(options.title),
            highlighting,
            theme_css());

        for(const auto &slide : slides)
        {
            html += "<section class=\"slide\">\n";
            html += slide;
            html += "</section>\n";
        }

        // A data: URL keeps the module's source opaque to the HTML parser and
        // can be import()ed from a file:// page.
        std::string webgl2_loader;
        if(options.webgl2_module)
        {
            webgl2_loader = std::format(
                "slidesMd.loadWebgl2Module = () => import('data:text/javascript;base64,{}').then((m) => m.default());\n",
                base64_encode(*options.webgl2_module));
        }

        html += std::format(
            R"(</div>
</div>
<div class="progress"><div class="progress-bar" id="progress"></div></div>
<script>
{}</script>
<script>
slidesMd.defaultRenderer = '{}';
{}slidesMd.resolveUrls(document.getElementById('deck'), location.href);
slidesMd.present();
</script>
</body>
</html>
)",
            presenter_js(),
            options.renderer,
            webgl2_loader);
        return html;
    }

} // namespace slides_md::cli
