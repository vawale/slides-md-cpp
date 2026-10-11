#include "cli/cli_options.hpp"

#include "cli/assets.hpp"

#include <algorithm>
#include <format>

namespace slides_md::cli
{

    namespace
    {

        std::string renderer_list()
        {
            std::string list;
            for(const auto name : available_renderers())
            {
                list += list.empty() ? "" : ", ";
                list += name;
            }
            return list;
        }

    } // namespace

    std::string usage()
    {
        return std::format(
            "Usage: slides-md [options] <deck.md>\n"
            "\n"
            "Converts a markdown deck into a single self-contained HTML presentation.\n"
            "Slides are separated by lines containing only '---'.\n"
            "\n"
            "Options:\n"
            "  -o, --output <file>  Output file (default: <deck>.html, '-' for stdout)\n"
            "  -t, --title <text>   Page title (default: deck file name)\n"
            "      --embed-images   Inline local images as data: URIs\n"
            "  -r, --renderer <name>\n"
            "                       Point cloud renderer: {} (default: {})\n"
            "  -h, --help           Show this help\n"
            "      --version        Show the version\n",
            renderer_list(),
            available_renderers().front());
    }

    std::expected<CliOptions, std::string> parse_arguments(std::span<const std::string_view> args)
    {
        CliOptions options;
        for(std::size_t i = 0; i < args.size(); ++i)
        {
            const auto arg = args[i];
            const auto value = [&]() -> std::expected<std::string_view, std::string> {
                if(i + 1 >= args.size())
                {
                    return std::unexpected{ std::format("option '{}' needs a value", arg) };
                }
                return args[++i];
            };

            if(arg == "-h" || arg == "--help")
            {
                options.show_help = true;
            }
            else if(arg == "--version")
            {
                options.show_version = true;
            }
            else if(arg == "--embed-images")
            {
                options.embed_images = true;
            }
            else if(arg == "-r" || arg == "--renderer")
            {
                const auto name = value();
                if(!name)
                {
                    return std::unexpected{ name.error() };
                }
                if(!std::ranges::contains(available_renderers(), *name))
                {
                    return std::unexpected{
                        std::format("unknown renderer '{}' (this build has: {})", *name, renderer_list())
                    };
                }
                options.renderer = *name;
            }
            else if(arg == "-o" || arg == "--output" || arg == "-t" || arg == "--title")
            {
                const auto text = value();
                if(!text)
                {
                    return std::unexpected{ text.error() };
                }
                if(arg == "-o" || arg == "--output")
                {
                    options.output = *text;
                }
                else
                {
                    options.title = *text;
                }
            }
            else if(arg.starts_with('-') && arg != "-")
            {
                return std::unexpected{ std::format("unknown option '{}'", arg) };
            }
            else if(options.input.empty())
            {
                options.input = arg;
            }
            else
            {
                return std::unexpected{ std::format("unexpected argument '{}'", arg) };
            }
        }

        if(options.show_help || options.show_version)
        {
            return options;
        }
        if(options.input.empty())
        {
            return std::unexpected{ std::string{ "missing input file" } };
        }
        if(options.output.empty())
        {
            options.output = std::filesystem::path{ options.input }.replace_extension(".html");
        }
        if(options.renderer.empty())
        {
            options.renderer = available_renderers().front();
        }
        if(options.title.empty())
        {
            options.title = options.input.stem().string();
        }
        return options;
    }

} // namespace slides_md::cli
