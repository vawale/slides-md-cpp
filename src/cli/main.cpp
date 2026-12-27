// slides-md: converts a markdown deck into a self-contained HTML presentation.

#include "cli/assets.hpp"
#include "cli/cli_options.hpp"
#include "cli/embed_assets.hpp"
#include "cli/presentation.hpp"
#include "core/block_parser.hpp"
#include "core/html_renderer.hpp"
#include "core/slide_splitter.hpp"

#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

    constexpr std::string_view version = SLIDES_MD_VERSION; // from CMakeLists.txt

    constexpr int exit_failure = 1;
    constexpr int exit_usage = 2;

    std::vector<std::string_view> to_arguments(int argc, char **argv)
    {
        // argv is the one unavoidable raw pointer + length pair; opt out of the
        // Safe Buffers check for just this conversion.
#ifdef __clang__
#    pragma clang unsafe_buffer_usage begin
#endif
        const std::span<char *> raw{ argv, static_cast<std::size_t>(argc) };
#ifdef __clang__
#    pragma clang unsafe_buffer_usage end
#endif
        std::vector<std::string_view> args;
        for(const auto *arg : raw.subspan(1))
        {
            args.emplace_back(arg);
        }
        return args;
    }

    int run(const slides_md::cli::CliOptions &options)
    {
        std::ifstream input{ options.input, std::ios::binary };
        if(!input)
        {
            std::println(stderr, "slides-md: cannot read '{}'", options.input.string());
            return exit_failure;
        }
        const std::string markdown{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{} };

        std::vector<std::string> warnings;
        std::vector<std::string> slides;
        for(const auto slide_markdown : slides_md::split_slides(markdown))
        {
            const auto [content, notes] = slides_md::split_notes(slide_markdown);
            auto document = slides_md::parse_document(content);
            slides_md::cli::embed_assets(
                document, options.input.parent_path(), { .images = options.embed_images }, warnings);
            slides.push_back(slides_md::render_html(document) + slides_md::render_notes(notes));
        }
        for(const auto &warning : warnings)
        {
            std::println(stderr, "slides-md: warning: {}", warning);
        }

        // Only embed the WebGL2 module (~100 KB) when a point cloud uses it.
        std::optional<std::string> webgl2_module;
        if(slides_md::cli::uses_renderer(slides, "webgl2", options.renderer))
        {
            webgl2_module = slides_md::cli::webgl2_renderer_js();
            if(!webgl2_module)
            {
                std::println(
                    stderr,
                    "slides-md: warning: this build has no webgl2 renderer; "
                    "point clouds that ask for it will not be shown");
            }
        }
        const auto html = slides_md::cli::build_presentation(
            slides,
            { .title = options.title, .renderer = options.renderer, .webgl2_module = std::move(webgl2_module) });
        if(options.output == "-")
        {
            std::cout << html;
            return std::cout ? 0 : exit_failure;
        }
        std::ofstream output{ options.output, std::ios::binary };
        output << html;
        if(!output)
        {
            std::println(stderr, "slides-md: cannot write '{}'", options.output.string());
            return exit_failure;
        }
        std::println(stderr, "slides-md: wrote {} slides to {}", slides.size(), options.output.string());
        return 0;
    }

} // namespace

int main(int argc, char **argv)
{
    try
    {
        const auto args = to_arguments(argc, argv);
        const auto options = slides_md::cli::parse_arguments(args);
        if(!options)
        {
            std::print(stderr, "slides-md: {}\n\n{}", options.error(), slides_md::cli::usage());
            return exit_usage;
        }
        if(options->show_help)
        {
            std::print("{}", slides_md::cli::usage());
            return 0;
        }
        if(options->show_version)
        {
            std::string renderers;
            for(const auto name : slides_md::cli::available_renderers())
            {
                renderers += renderers.empty() ? "" : ", ";
                renderers += name;
            }
            std::println(
                "slides-md {} (web assets {}; point cloud renderers: {})",
                version,
                slides_md::cli::web_assets_hash().substr(0, 12),
                renderers);
            return 0;
        }
        return run(*options);
    }
    catch(const std::exception &error)
    {
        std::println(stderr, "slides-md: {}", error.what());
        return exit_failure;
    }
}
