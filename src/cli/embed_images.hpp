#pragma once

#include "core/ast.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace slides_md::cli
{

    // Replaces local image sources (relative or absolute file paths) with
    // data: URIs read from disk, so the output is a single file. Relative
    // paths are resolved against `base_directory`. Remote URLs are left alone;
    // unreadable files are kept as they are and reported in `warnings`.
    void
    embed_images(Document &document, const std::filesystem::path &base_directory, std::vector<std::string> &warnings);

} // namespace slides_md::cli
