#include "core/point_cloud.hpp"

#include "core/text.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <optional>
#include <unordered_set>

namespace slides_md
{
    namespace
    {

        // ---- PLY header ----

        enum class PlyFormat
        {
            ascii,
            binary_little_endian,
            binary_big_endian,
        };

        enum class PlyType
        {
            int8,
            uint8,
            int16,
            uint16,
            int32,
            uint32,
            float32,
            float64,
        };

        std::optional<PlyType> parse_ply_type(std::string_view name)
        {
            if(name == "char" || name == "int8") return PlyType::int8;
            if(name == "uchar" || name == "uint8") return PlyType::uint8;
            if(name == "short" || name == "int16") return PlyType::int16;
            if(name == "ushort" || name == "uint16") return PlyType::uint16;
            if(name == "int" || name == "int32") return PlyType::int32;
            if(name == "uint" || name == "uint32") return PlyType::uint32;
            if(name == "float" || name == "float32") return PlyType::float32;
            if(name == "double" || name == "float64") return PlyType::float64;
            return std::nullopt;
        }

        constexpr std::size_t type_size(PlyType type)
        {
            switch(type)
            {
                case PlyType::int8:
                case PlyType::uint8: return 1;
                case PlyType::int16:
                case PlyType::uint16: return 2;
                case PlyType::int32:
                case PlyType::uint32:
                case PlyType::float32: return 4;
                case PlyType::float64: return 8;
            }
            return 0;
        }

        struct PlyProperty
        {
            std::string name;
            PlyType type = PlyType::float32;
            bool is_list = false;
            PlyType count_type = PlyType::uint8; // list length type
        };

        struct PlyElement
        {
            std::string name;
            std::size_t count = 0;
            std::vector<PlyProperty> properties;
        };

        struct PlyHeader
        {
            PlyFormat format = PlyFormat::ascii;
            std::vector<PlyElement> elements;
            std::size_t data_offset = 0;
        };

        std::vector<std::string_view> split_words(std::string_view line)
        {
            std::vector<std::string_view> words;
            std::size_t pos = 0;
            while(true)
            {
                const auto begin = line.find_first_not_of(" \t", pos);
                if(begin == std::string_view::npos)
                {
                    break;
                }
                const auto end = std::min(line.find_first_of(" \t", begin), line.size());
                words.push_back(line.substr(begin, end - begin));
                pos = end;
            }
            return words;
        }

        // std::from_chars takes a pointer range; this is the only place that
        // needs pointer arithmetic, so it opts out of Safe Buffers locally.
        template<typename Number>
        std::optional<Number> to_number(std::string_view text)
        {
            Number value{};
#ifdef __clang__
#    pragma clang unsafe_buffer_usage begin
#endif
            const auto *const end = text.data() + text.size();
            // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage): bounded by `end`, not a C string
            const auto [ptr, error] = std::from_chars(text.data(), end, value);
#ifdef __clang__
#    pragma clang unsafe_buffer_usage end
#endif
            if(error != std::errc{} || ptr != end)
            {
                return std::nullopt;
            }
            return value;
        }

        std::expected<PlyHeader, std::string> parse_ply_header(std::string_view bytes)
        {
            PlyHeader header;
            std::size_t pos = 0;
            bool first_line = true;
            while(true)
            {
                const auto end = bytes.find('\n', pos);
                if(end == std::string_view::npos)
                {
                    return std::unexpected{ std::string{ "PLY header has no end_header" } };
                }
                auto line = bytes.substr(pos, end - pos);
                if(line.ends_with('\r'))
                {
                    line.remove_suffix(1);
                }
                pos = end + 1;

                const auto words = split_words(line);
                if(first_line)
                {
                    if(words.size() != 1 || words.front() != "ply")
                    {
                        return std::unexpected{ std::string{ "not a PLY file" } };
                    }
                    first_line = false;
                    continue;
                }
                if(words.empty() || words.front() == "comment" || words.front() == "obj_info")
                {
                    continue;
                }
                if(words.front() == "end_header")
                {
                    header.data_offset = pos;
                    return header;
                }
                if(words.front() == "format" && words.size() >= 2)
                {
                    if(words[1] == "ascii")
                    {
                        header.format = PlyFormat::ascii;
                    }
                    else if(words[1] == "binary_little_endian")
                    {
                        header.format = PlyFormat::binary_little_endian;
                    }
                    else if(words[1] == "binary_big_endian")
                    {
                        header.format = PlyFormat::binary_big_endian;
                    }
                    else
                    {
                        return std::unexpected{ std::format("unsupported PLY format '{}'", words[1]) };
                    }
                }
                else if(words.front() == "element" && words.size() == 3)
                {
                    const auto count = to_number<std::size_t>(words[2]);
                    if(!count)
                    {
                        return std::unexpected{ std::format("bad element count '{}'", words[2]) };
                    }
                    header.elements.push_back(
                        PlyElement{ .name = std::string{ words[1] }, .count = *count, .properties = {} });
                }
                else if(words.front() == "property" && !header.elements.empty())
                {
                    PlyProperty property;
                    if(words.size() == 5 && words[1] == "list")
                    {
                        const auto count_type = parse_ply_type(words[2]);
                        const auto type = parse_ply_type(words[3]);
                        if(!count_type || !type)
                        {
                            return std::unexpected{ std::format("bad PLY property '{}'", line) };
                        }
                        property = PlyProperty{
                            .name = std::string{ words[4] },
                            .type = *type,
                            .is_list = true,
                            .count_type = *count_type,
                        };
                    }
                    else if(words.size() == 3)
                    {
                        const auto type = parse_ply_type(words[1]);
                        if(!type)
                        {
                            return std::unexpected{ std::format("bad PLY property '{}'", line) };
                        }
                        property = PlyProperty{
                            .name = std::string{ words[2] },
                            .type = *type,
                            .is_list = false,
                            .count_type = PlyType::uint8,
                        };
                    }
                    else
                    {
                        return std::unexpected{ std::format("bad PLY property '{}'", line) };
                    }
                    header.elements.back().properties.push_back(std::move(property));
                }
                else
                {
                    return std::unexpected{ std::format("unexpected PLY header line '{}'", line) };
                }
            }
        }

        // ---- PLY body ----

        // Reads property values one at a time from the body, in either encoding.
        class PlyReader
        {
        public:
            PlyReader(std::string_view body, PlyFormat format)
                : m_body{ body }
                , m_format{ format }
            {}

            std::optional<double> read(PlyType type)
            {
                return m_format == PlyFormat::ascii ? read_ascii() : read_binary(type);
            }

        private:
            std::optional<double> read_ascii()
            {
                const auto begin = m_body.find_first_not_of(" \t\r\n", m_pos);
                if(begin == std::string_view::npos)
                {
                    return std::nullopt;
                }
                const auto end = std::min(m_body.find_first_of(" \t\r\n", begin), m_body.size());
                m_pos = end;
                return to_number<double>(m_body.substr(begin, end - begin));
            }

            std::optional<double> read_binary(PlyType type)
            {
                const auto size = type_size(type);
                if(m_pos + size > m_body.size())
                {
                    return std::nullopt;
                }
                std::uint64_t bits = 0;
                for(std::size_t i = 0; i < size; ++i)
                {
                    const auto byte = static_cast<std::uint64_t>(static_cast<unsigned char>(m_body[m_pos + i]));
                    const auto shift = m_format == PlyFormat::binary_little_endian ? i : size - 1 - i;
                    bits |= byte << (8 * shift);
                }
                m_pos += size;

                switch(type)
                {
                    case PlyType::int8: return static_cast<std::int8_t>(bits);
                    case PlyType::uint8: return static_cast<std::uint8_t>(bits);
                    case PlyType::int16: return static_cast<std::int16_t>(bits);
                    case PlyType::uint16: return static_cast<std::uint16_t>(bits);
                    case PlyType::int32: return static_cast<std::int32_t>(bits);
                    case PlyType::uint32: return static_cast<std::uint32_t>(bits);
                    case PlyType::float32: return std::bit_cast<float>(static_cast<std::uint32_t>(bits));
                    case PlyType::float64: return std::bit_cast<double>(bits);
                }
                return std::nullopt;
            }

            std::string_view m_body;
            PlyFormat m_format;
            std::size_t m_pos = 0;
        };

        std::uint8_t to_color_channel(double value, PlyType type)
        {
            // Integer channels are 0-255; floating-point channels are 0-1.
            const bool is_float = type == PlyType::float32 || type == PlyType::float64;
            const auto scaled = is_float ? value * 255.0 : value;
            return static_cast<std::uint8_t>(std::clamp(std::lround(scaled), 0L, 255L));
        }

        // ---- packing helpers ----

        void append_u16(std::string &out, std::uint16_t value)
        {
            out += static_cast<char>(value & 0xffU);
            out += static_cast<char>(value >> 8U);
        }

        void append_u32(std::string &out, std::uint32_t value)
        {
            for(unsigned shift = 0; shift < 32; shift += 8)
            {
                out += static_cast<char>((value >> shift) & 0xffU);
            }
        }

        void append_f32(std::string &out, float value)
        {
            append_u32(out, std::bit_cast<std::uint32_t>(value));
        }

        struct BoundingBox
        {
            std::array<float, 3> min{};
            std::array<float, 3> max{};
        };

        BoundingBox bounding_box(const PointCloud &cloud)
        {
            constexpr auto infinity = std::numeric_limits<float>::infinity();
            BoundingBox box{ .min = { infinity, infinity, infinity }, .max = { -infinity, -infinity, -infinity } };
            for(std::size_t i = 0; i < cloud.positions.size(); ++i)
            {
                const auto axis = i % 3;
                box.min.at(axis) = std::min(box.min.at(axis), cloud.positions[i]);
                box.max.at(axis) = std::max(box.max.at(axis), cloud.positions[i]);
            }
            if(cloud.positions.empty())
            {
                box = {};
            }
            return box;
        }

        void copy_point(const PointCloud &from, std::size_t index, PointCloud &to)
        {
            for(std::size_t axis = 0; axis < 3; ++axis)
            {
                to.positions.push_back(from.positions.at(index * 3 + axis));
                if(!from.colors.empty())
                {
                    to.colors.push_back(from.colors.at(index * 3 + axis));
                }
            }
        }

    } // namespace

    std::expected<PointCloud, std::string> parse_ply(std::string_view bytes)
    {
        const auto header = parse_ply_header(bytes);
        if(!header)
        {
            return std::unexpected{ header.error() };
        }
        PlyReader reader{ bytes.substr(header->data_offset), header->format };

        const auto skip_property = [&](const PlyProperty &property) -> bool {
            if(!property.is_list)
            {
                return reader.read(property.type).has_value();
            }
            const auto count = reader.read(property.count_type);
            if(!count)
            {
                return false;
            }
            for(auto i = static_cast<std::size_t>(*count); i > 0; --i)
            {
                if(!reader.read(property.type))
                {
                    return false;
                }
            }
            return true;
        };

        for(const auto &element : header->elements)
        {
            if(element.name != "vertex")
            {
                // Skip elements stored before the vertices (rare but legal).
                for(std::size_t i = 0; i < element.count; ++i)
                {
                    for(const auto &property : element.properties)
                    {
                        if(!skip_property(property))
                        {
                            return std::unexpected{ std::string{ "PLY data is truncated" } };
                        }
                    }
                }
                continue;
            }

            // Map property names to point components: 0-2 = x/y/z, 3-5 = r/g/b.
            constexpr std::array<std::string_view, 6> names{ "x", "y", "z", "red", "green", "blue" };
            std::vector<std::optional<std::size_t>> component(element.properties.size());
            std::array<bool, 6> present{};
            for(std::size_t p = 0; p < element.properties.size(); ++p)
            {
                const auto &property = element.properties.at(p);
                const auto match = std::ranges::find(names, property.name);
                if(match != names.end() && !property.is_list)
                {
                    const auto index = static_cast<std::size_t>(match - names.begin());
                    component.at(p) = index;
                    present.at(index) = true;
                }
            }
            if(!present[0] || !present[1] || !present[2])
            {
                return std::unexpected{ std::string{ "PLY vertices have no x/y/z" } };
            }
            const bool has_colors = present[3] && present[4] && present[5];

            PointCloud cloud;
            cloud.positions.reserve(element.count * 3);
            if(has_colors)
            {
                cloud.colors.reserve(element.count * 3);
            }
            for(std::size_t i = 0; i < element.count; ++i)
            {
                std::array<double, 6> values{};
                for(std::size_t p = 0; p < element.properties.size(); ++p)
                {
                    const auto &property = element.properties.at(p);
                    if(!component.at(p))
                    {
                        if(!skip_property(property))
                        {
                            return std::unexpected{ std::string{ "PLY data is truncated" } };
                        }
                        continue;
                    }
                    const auto value = reader.read(property.type);
                    if(!value)
                    {
                        return std::unexpected{ std::string{ "PLY data is truncated" } };
                    }
                    values.at(*component.at(p)) = *value;
                    if(*component.at(p) >= 3)
                    {
                        values.at(*component.at(p)) = to_color_channel(*value, property.type);
                    }
                }
                if(!std::isfinite(values[0]) || !std::isfinite(values[1]) || !std::isfinite(values[2]))
                {
                    continue; // e.g. missing measurements in organized scans
                }
                for(std::size_t axis = 0; axis < 3; ++axis)
                {
                    cloud.positions.push_back(static_cast<float>(values.at(axis)));
                    if(has_colors)
                    {
                        cloud.colors.push_back(static_cast<std::uint8_t>(values.at(axis + 3)));
                    }
                }
            }
            return cloud;
        }
        return std::unexpected{ std::string{ "PLY file has no vertex element" } };
    }

    PointCloud downsample(const PointCloud &cloud, std::size_t max_points)
    {
        const auto count = cloud.size();
        if(count <= max_points || max_points == 0)
        {
            return cloud;
        }

        const auto box = bounding_box(cloud);
        const auto extent = std::max({ box.max[0] - box.min[0], box.max[1] - box.min[1], box.max[2] - box.min[2] });

        constexpr std::uint64_t axis_bits = 21;
        constexpr std::uint64_t axis_mask = (std::uint64_t{ 1 } << axis_bits) - 1;
        const auto voxel_key = [&](std::size_t i, float voxel) {
            std::uint64_t key = 0;
            for(std::size_t axis = 0; axis < 3; ++axis)
            {
                const auto cell = (cloud.positions.at(i * 3 + axis) - box.min.at(axis)) / voxel;
                key |= (static_cast<std::uint64_t>(cell) & axis_mask) << (axis * axis_bits);
            }
            return key;
        };
        const auto occupied_voxels = [&](float voxel) {
            std::unordered_set<std::uint64_t> voxels;
            voxels.reserve(max_points * 2);
            for(std::size_t i = 0; i < count && voxels.size() <= max_points; ++i)
            {
                voxels.insert(voxel_key(i, voxel));
            }
            return voxels.size();
        };

        PointCloud result;
        if(extent > 0.0F)
        {
            // Find (roughly) the smallest voxel size that keeps us within budget.
            constexpr int iterations = 10;
            constexpr float finest_fraction = 1.0F / 65536.0F;
            auto fine = extent * finest_fraction; // too many voxels
            auto coarse = extent;                 // few voxels: always within budget
            for(int i = 0; i < iterations; ++i)
            {
                const auto middle = std::sqrt(fine * coarse);
                (occupied_voxels(middle) <= max_points ? coarse : fine) = middle;
            }

            std::unordered_set<std::uint64_t> seen;
            seen.reserve(max_points * 2);
            for(std::size_t i = 0; i < count; ++i)
            {
                if(seen.insert(voxel_key(i, coarse)).second)
                {
                    copy_point(cloud, i, result);
                }
            }
        }

        if(result.size() == 0 || result.size() > max_points)
        {
            // Degenerate box or rounding: take every n-th point instead.
            const auto source = result.size() == 0 ? cloud : result;
            result = {};
            const auto stride = (source.size() + max_points - 1) / max_points;
            for(std::size_t i = 0; i < source.size(); i += stride)
            {
                copy_point(source, i, result);
            }
        }
        return result;
    }

    std::string pack(const PointCloud &cloud)
    {
        constexpr float max_u16 = 65535.0F;
        const auto box = bounding_box(cloud);
        const bool has_colors = !cloud.colors.empty();

        std::string out;
        out.reserve(packed_header_size + cloud.size() * (has_colors ? 9 : 6));
        out += packed_magic;
        append_u32(out, packed_version);
        append_u32(out, static_cast<std::uint32_t>(cloud.size()));
        append_u32(out, has_colors ? 1U : 0U);
        for(const auto value : box.min)
        {
            append_f32(out, value);
        }
        for(const auto value : box.max)
        {
            append_f32(out, value);
        }
        for(std::size_t i = 0; i < cloud.positions.size(); ++i)
        {
            const auto axis = i % 3;
            const auto size = box.max.at(axis) - box.min.at(axis);
            const auto normalized = size > 0.0F ? (cloud.positions[i] - box.min.at(axis)) / size : 0.0F;
            append_u16(out, static_cast<std::uint16_t>(std::lround(std::clamp(normalized, 0.0F, 1.0F) * max_u16)));
        }
        for(const auto channel : cloud.colors)
        {
            out += static_cast<char>(channel);
        }
        return out;
    }

    std::expected<std::string, std::string> pack_ply(std::string_view bytes, std::size_t max_points)
    {
        return parse_ply(bytes).transform([&](const PointCloud &cloud) { return pack(downsample(cloud, max_points)); });
    }

    std::expected<PackedCloudView, std::string> unpack(std::span<const std::byte> bytes)
    {
        if(bytes.size() < packed_header_size)
        {
            return std::unexpected("packed point cloud is truncated");
        }
        const auto read_u32 = [&](std::size_t offset) {
            std::array<std::byte, 4> raw{};
            std::ranges::copy(bytes.subspan(offset, 4), raw.begin());
            std::uint32_t value = 0;
            for(std::size_t i = 0; i < raw.size(); ++i)
            {
                value |= std::to_integer<std::uint32_t>(raw.at(i)) << (8U * i);
            }
            return value;
        };
        const auto read_f32 = [&](std::size_t offset) { return std::bit_cast<float>(read_u32(offset)); };

        const auto magic = bytes.first(packed_magic.size());
        if(!std::ranges::equal(magic, packed_magic, {}, {}, [](char c) { return static_cast<std::byte>(c); }))
        {
            return std::unexpected("not a packed point cloud");
        }
        if(read_u32(4) != packed_version)
        {
            // Plain concatenation: std::format would add ~280 KB to the WebGL2 renderer.
            return std::unexpected("unsupported packed point cloud version " + std::to_string(read_u32(4)));
        }

        PackedCloudView view;
        view.count = read_u32(8);
        const bool has_colors = (read_u32(12) & 1U) != 0;
        for(std::size_t axis = 0; axis < 3; ++axis)
        {
            view.min.at(axis) = read_f32(16 + 4 * axis);
            view.max.at(axis) = read_f32(28 + 4 * axis);
        }
        const std::size_t position_size = std::size_t{ view.count } * 6;
        const std::size_t color_size = has_colors ? std::size_t{ view.count } * 3 : 0;
        if(bytes.size() - packed_header_size < position_size + color_size)
        {
            return std::unexpected("packed point cloud is truncated");
        }
        view.positions = bytes.subspan(packed_header_size, position_size);
        view.colors = bytes.subspan(packed_header_size + position_size, color_size);
        return view;
    }

} // namespace slides_md
