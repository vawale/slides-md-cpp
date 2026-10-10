#pragma once

#include "core/ast.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace slides_md::cli
{

    struct EmbedOptions
    {
        bool images = false; // inline local images as data: URIs
    };

    // Inlines local files referenced by the deck as data: URIs, so the output
    // is a single file. Relative paths are resolved against `base_directory`;
    // remote URLs are left alone; problems are reported in `warnings`.
    //
    // Point clouds are always embedded: the PLY file is parsed, downsampled to
    // the widget's max-points and packed (see point_cloud.hpp), because the
    // CLI output has no WASM module to do that in the browser.
    void embed_assets(
        Document &document,
        const std::filesystem::path &base_directory,
        const EmbedOptions &options,
        std::vector<std::string> &warnings);

} // namespace slides_md::cli
