#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace slides_md
{

    struct PointCloud
    {
        std::vector<float> positions;     // x, y, z per point
        std::vector<std::uint8_t> colors; // r, g, b per point; empty if the source has none

        [[nodiscard]] std::size_t size() const
        {
            return positions.size() / 3;
        }
    };

    // Reads the vertex element of a PLY file (ascii, binary_little_endian or
    // binary_big_endian): x/y/z and, if present, red/green/blue. Other
    // properties and elements are skipped; non-finite points are dropped.
    [[nodiscard]] std::expected<PointCloud, std::string> parse_ply(std::string_view bytes);

    // Reduces a cloud to at most `max_points` with a voxel grid (one point per
    // voxel), falling back to uniform striding for any remaining excess.
    [[nodiscard]] PointCloud downsample(const PointCloud &cloud, std::size_t max_points);

    // Compact, GPU-friendly binary layout shared with presenter.js:
    //
    //   offset  size        field
    //   0       4           magic "SMPC"
    //   4       4           version (1)
    //   8       4           point count n
    //   12      4           flags (bit 0: has colors)
    //   16      12          bounding box min (3 x float32)
    //   28      12          bounding box max (3 x float32)
    //   40      6n          positions: uint16 x, y, z, normalized to the box
    //   40+6n   3n          colors: uint8 r, g, b (if flag set)
    //
    // All values are little-endian.
    inline constexpr std::string_view packed_magic = "SMPC";
    inline constexpr std::uint32_t packed_version = 1;
    inline constexpr std::size_t packed_header_size = 40;

    [[nodiscard]] std::string pack(const PointCloud &cloud);

    // A validated view into packed bytes; the spans point into the input.
    struct PackedCloudView
    {
        std::uint32_t count = 0;
        std::array<float, 3> min{};
        std::array<float, 3> max{};
        std::span<const std::byte> positions; // 6 bytes per point (uint16 x, y, z)
        std::span<const std::byte> colors;    // 3 bytes per point, or empty
    };

    [[nodiscard]] std::expected<PackedCloudView, std::string> unpack(std::span<const std::byte> bytes);

    // Default point budget for slides: enough detail, a few MB once packed.
    inline constexpr std::size_t default_max_points = 300'000;

    // Parse, downsample and pack in one step.
    [[nodiscard]] std::expected<std::string, std::string> pack_ply(std::string_view bytes, std::size_t max_points);

} // namespace slides_md
