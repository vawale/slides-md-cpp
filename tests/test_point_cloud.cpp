#include "core/attributes.hpp"
#include "core/point_cloud.hpp"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

using slides_md::parse_ply;

namespace
{

    // Appends a float32 in the given byte order.
    void put_float(std::string &out, float value, bool little_endian)
    {
        const auto bits = std::bit_cast<std::uint32_t>(value);
        for(unsigned i = 0; i < 4; ++i)
        {
            const auto shift = little_endian ? i * 8 : (3 - i) * 8;
            out += static_cast<char>((bits >> shift) & 0xffU);
        }
    }

    std::uint32_t read_u32(const std::string &bytes, std::size_t offset)
    {
        std::uint32_t value = 0;
        for(unsigned i = 0; i < 4; ++i)
        {
            value |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes.at(offset + i))) << (i * 8);
        }
        return value;
    }

    slides_md::PointCloud grid_cloud(std::size_t side)
    {
        slides_md::PointCloud cloud;
        for(std::size_t x = 0; x < side; ++x)
        {
            for(std::size_t y = 0; y < side; ++y)
            {
                cloud.positions.insert(cloud.positions.end(), { static_cast<float>(x), static_cast<float>(y), 0.0F });
            }
        }
        return cloud;
    }

} // namespace

TEST_CASE("parse_attributes")
{
    const auto attributes = slides_md::parse_attributes(R"(src="my scan.ply" point-size=2 auto-rotate up='-y')");
    REQUIRE(attributes.size() == 4);
    CHECK(slides_md::find_attribute(attributes, "src") == "my scan.ply");
    CHECK(slides_md::find_attribute(attributes, "point-size") == "2");
    CHECK(slides_md::find_attribute(attributes, "auto-rotate") == "");
    CHECK(slides_md::find_attribute(attributes, "up") == "-y");
    CHECK_FALSE(slides_md::find_attribute(attributes, "missing"));
    CHECK(slides_md::parse_attributes("   ").empty());
}

TEST_CASE("ascii PLY with colors, extra properties and faces")
{
    const auto cloud = parse_ply(
        "ply\r\n"
        "format ascii 1.0\r\n"
        "comment made by hand\r\n"
        "element vertex 2\r\n"
        "property float x\r\nproperty float y\r\nproperty float z\r\n"
        "property float nx\r\n"
        "property uchar red\r\nproperty uchar green\r\nproperty uchar blue\r\n"
        "element face 1\r\n"
        "property list uchar int vertex_indices\r\n"
        "end_header\r\n"
        "1 2 3 0.5 255 0 10\r\n"
        "-1.5 0 4e2 0 1 2 3\r\n"
        "3 0 1 1\r\n");
    REQUIRE(cloud);
    CHECK(cloud->size() == 2);
    CHECK(cloud->positions == std::vector<float>{ 1, 2, 3, -1.5F, 0, 400 });
    CHECK(cloud->colors == std::vector<std::uint8_t>{ 255, 0, 10, 1, 2, 3 });
}

TEST_CASE("binary PLY in both byte orders, with an element before the vertices")
{
    for(const bool little_endian : { true, false })
    {
        std::string ply = "ply\nformat ";
        ply += little_endian ? "binary_little_endian" : "binary_big_endian";
        ply += " 1.0\n"
               "element camera 1\nproperty list uchar float matrix\n"
               "element vertex 2\nproperty float x\nproperty float y\nproperty float z\n"
               "property float red\nproperty float green\nproperty float blue\n"
               "end_header\n";
        ply += static_cast<char>(2); // camera: list of 2 floats
        put_float(ply, 9.0F, little_endian);
        put_float(ply, 9.0F, little_endian);
        for(const float value : { 0.25F, -2.0F, 1e3F, 1.0F, 0.5F, 0.0F, 4.0F, 5.0F, 6.0F, 0.0F, 0.0F, 1.0F })
        {
            put_float(ply, value, little_endian);
        }

        const auto cloud = parse_ply(ply);
        REQUIRE(cloud);
        CHECK(cloud->positions == std::vector<float>{ 0.25F, -2.0F, 1e3F, 4, 5, 6 });
        CHECK(cloud->colors == std::vector<std::uint8_t>{ 255, 128, 0, 0, 0, 255 });
    }
}

TEST_CASE("non-finite points are dropped and colors are optional")
{
    std::string ply = "ply\nformat binary_little_endian 1.0\nelement vertex 2\n"
                      "property float x\nproperty float y\nproperty float z\nend_header\n";
    for(const float value : { std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F, 1.0F, 2.0F, 3.0F })
    {
        put_float(ply, value, true);
    }
    const auto cloud = parse_ply(ply);
    REQUIRE(cloud);
    CHECK(cloud->positions == std::vector<float>{ 1, 2, 3 });
    CHECK(cloud->colors.empty());
}

TEST_CASE("PLY errors")
{
    CHECK(parse_ply("hello").error() == "PLY header has no end_header");
    CHECK(parse_ply("solid\nend_header\n").error() == "not a PLY file");
    CHECK(
        parse_ply("ply\nformat ascii 1.0\nelement vertex 1\nproperty float x\nend_header\n1\n").error()
        == "PLY vertices have no x/y/z");
    CHECK(
        parse_ply(
            "ply\nformat ascii 1.0\nelement vertex 2\nproperty float x\nproperty float y\n"
            "property float z\nend_header\n1 2 3\n")
            .error()
        == "PLY data is truncated");
    CHECK(
        parse_ply("ply\nformat binary_middle_endian 1.0\nend_header\n").error()
        == "unsupported PLY format 'binary_middle_endian'");
}

TEST_CASE("downsample keeps clouds within the point budget")
{
    const auto cloud = grid_cloud(100); // 10'000 points
    CHECK(slides_md::downsample(cloud, 20'000).size() == 10'000);

    const auto reduced = slides_md::downsample(cloud, 1'000);
    CHECK(reduced.size() <= 1'000);
    CHECK(reduced.size() >= 250); // a voxel grid should use most of the budget

    slides_md::PointCloud same_point;
    for(int i = 0; i < 50; ++i)
    {
        same_point.positions.insert(same_point.positions.end(), { 1.0F, 1.0F, 1.0F });
    }
    CHECK(slides_md::downsample(same_point, 10).size() == 10); // degenerate box: striding
}

TEST_CASE("pack writes the documented layout")
{
    slides_md::PointCloud cloud;
    cloud.positions = { 0, 0, 0, 2, 4, 0 };
    cloud.colors = { 1, 2, 3, 4, 5, 6 };
    const auto packed = slides_md::pack(cloud);

    REQUIRE(packed.size() == slides_md::packed_header_size + 2 * 6 + 2 * 3);
    CHECK(packed.substr(0, 4) == "SMPC");
    CHECK(read_u32(packed, 4) == 1);
    CHECK(read_u32(packed, 8) == 2);
    CHECK(read_u32(packed, 12) == 1);
    CHECK(std::bit_cast<float>(read_u32(packed, 28)) == 2.0F); // max x
    CHECK(std::bit_cast<float>(read_u32(packed, 32)) == 4.0F); // max y

    // Second point: x and y at the top of the box, z in a flat dimension.
    const auto u16 = [&](std::size_t offset) {
        return static_cast<unsigned>(static_cast<unsigned char>(packed.at(offset)))
               | static_cast<unsigned>(static_cast<unsigned char>(packed.at(offset + 1))) << 8U;
    };
    CHECK(u16(40) == 0);
    CHECK(u16(46) == 65535);
    CHECK(u16(48) == 65535);
    CHECK(u16(50) == 0);
    CHECK(packed.substr(52) == std::string{ 1, 2, 3, 4, 5, 6 });
}

TEST_CASE("pack_ply reports parse errors")
{
    CHECK(slides_md::pack_ply("nope", 10).error() == "PLY header has no end_header");
}

TEST_CASE("unpack reads what pack writes and rejects bad input")
{
    slides_md::PointCloud cloud;
    cloud.positions = { -1, 0, 0, 2, 4, 1 };
    cloud.colors = { 1, 2, 3, 4, 5, 6 };
    const auto packed = slides_md::pack(cloud);
    const std::vector<std::uint8_t> bytes(packed.begin(), packed.end());

    const auto view = slides_md::unpack(std::as_bytes(std::span{ bytes }));
    REQUIRE(view.has_value());
    CHECK(view->count == 2);
    CHECK(view->min == std::array{ -1.0F, 0.0F, 0.0F });
    CHECK(view->max == std::array{ 2.0F, 4.0F, 1.0F });
    CHECK(view->positions.size() == 12);
    CHECK(view->colors.size() == 6);
    CHECK(std::to_integer<int>(view->colors.back()) == 6);

    cloud.colors.clear();
    const auto uncolored = slides_md::pack(cloud);
    const std::vector<std::uint8_t> uncolored_bytes(uncolored.begin(), uncolored.end());
    CHECK(slides_md::unpack(std::as_bytes(std::span{ uncolored_bytes }))->colors.empty());

    const auto truncated = std::as_bytes(std::span{ bytes }).first(bytes.size() - 1);
    CHECK(slides_md::unpack(truncated).error() == "packed point cloud is truncated");
    auto wrong_magic = bytes;
    wrong_magic[0] = 'X';
    CHECK(slides_md::unpack(std::as_bytes(std::span{ wrong_magic })).error() == "not a packed point cloud");
}
