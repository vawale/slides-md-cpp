#include "cli/presentation.hpp"

#include "cli/assets.hpp"
#include "core/html_renderer.hpp"

#include <format>

namespace slides_md::cli
{

    std::string build_presentation(std::span<const std::string> slides, const PresentationOptions &options)
    {
        constexpr std::string_view highlight_js_cdn = "https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0";

        std::string html = std::format(
            R"(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="generator" content="slides-md">
<title>{0}</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 viewBox=%220 0 16 16%22%3E%3Crect x=%221%22 y=%223%22 width=%2214%22 height=%2210%22 rx=%221.5%22 fill=%22%2342affa%22/%3E%3C/svg%3E">
<link rel="stylesheet" href="{1}/styles/github-dark.min.css">
<script src="{1}/highlight.min.js"></script>
<script type="importmap">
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
            highlight_js_cdn,
            theme_css());

        for(const auto &slide : slides)
        {
            html += "<section class=\"slide\">\n";
            html += slide;
            html += "</section>\n";
        }

        html += std::format(
            R"(</div>
</div>
<div class="progress"><div class="progress-bar" id="progress"></div></div>
<script>
{}</script>
<script>
slidesMd.resolveUrls(document.getElementById('deck'), location.href);
slidesMd.present();
</script>
</body>
</html>
)",
            presenter_js());
        return html;
    }

} // namespace slides_md::cli
