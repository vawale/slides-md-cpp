#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace slides_md::cli
{

    struct CliOptions
    {
        std::filesystem::path input;
        std::filesystem::path output; // "-" writes to stdout
        std::string title;
        std::string renderer; // point cloud renderer; defaults to the build's preferred one
        bool embed_images = false;
        bool show_help = false;
        bool show_version = false;
    };

    [[nodiscard]] std::string usage();

    // Parses command-line arguments (without the program name). On error,
    // returns a message suitable for printing before the usage text.
    [[nodiscard]] std::expected<CliOptions, std::string> parse_arguments(std::span<const std::string_view> args);

} // namespace slides_md::cli
