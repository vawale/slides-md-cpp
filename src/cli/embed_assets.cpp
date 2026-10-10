#include "cli/embed_assets.hpp"

#include "cli/base64.hpp"
#include "core/point_cloud.hpp"
#include "core/text.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

namespace slides_md::cli
{
    namespace
    {

        // "http:", "data:", "C:" ... A scheme is at least two characters, so
        // Windows drive letters still count as local paths.
        bool has_url_scheme(std::string_view source)
        {
            const auto colon = source.find(':');
            if(colon == std::string_view::npos || colon < 2)
            {
                return false;
            }
            return std::ranges::all_of(source.substr(0, colon), [](char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+'
                       || c == '-' || c == '.';
            });
        }

        std::optional<std::string_view> mime_type(const std::filesystem::path &path)
        {
            constexpr std::array<std::pair<std::string_view, std::string_view>, 7> types{
                {
                    { ".png", "image/png" },
                    { ".jpg", "image/jpeg" },
                    { ".jpeg", "image/jpeg" },
                    { ".gif", "image/gif" },
                    { ".svg", "image/svg+xml" },
                    { ".webp", "image/webp" },
                    { ".avif", "image/avif" },
                },
            };
            auto extension = path.extension().string();
            std::ranges::transform(extension, extension.begin(), [](char c) {
                return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
            });
            const auto match =
                std::ranges::find(types, extension, &std::pair<std::string_view, std::string_view>::first);
            if(match == types.end())
            {
                return std::nullopt;
            }
            return match->second;
        }

        std::optional<std::string> read_file(const std::filesystem::path &path)
        {
            std::ifstream file{ path, std::ios::binary };
            if(!file)
            {
                return std::nullopt;
            }
            return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
        }

        bool is_local_path(std::string_view source)
        {
            return !source.empty() && !has_url_scheme(source) && !source.starts_with("//");
        }

        std::optional<std::size_t> parse_count(std::string_view text)
        {
            if(text.empty() || text.find_first_not_of("0123456789'_") != std::string_view::npos)
            {
                return std::nullopt;
            }
            std::size_t value = 0;
            for(const char c : text)
            {
                if(c >= '0' && c <= '9')
                {
                    value = value * 10 + static_cast<std::size_t>(c - '0');
                }
            }
            return value;
        }

        class AssetEmbedder
        {
        public:
            AssetEmbedder(
                const std::filesystem::path &base_directory,
                const EmbedOptions &options,
                std::vector<std::string> &warnings)
                : m_base_directory{ base_directory }
                , m_options{ options }
                , m_warnings{ warnings }
            {}

            void visit(Blocks &blocks)
            {
                for(auto &block : blocks)
                {
                    std::visit(
                        Overloaded{
                            [&](Heading &heading) { visit(heading.content); },
                            [&](Paragraph &paragraph) { visit(paragraph.content); },
                            [&](CodeBlock &) {},
                            [&](Widget &widget) { embed(widget); },
                            [&](Table &table) {
                                for(auto &cell : table.header)
                                {
                                    visit(cell);
                                }
                                for(auto &row : table.rows)
                                {
                                    for(auto &cell : row)
                                    {
                                        visit(cell);
                                    }
                                }
                            },
                            [&](BlockQuote &quote) { visit(quote.children); },
                            [&](List &list) {
                                for(auto &item : list.items)
                                {
                                    visit(item.children);
                                }
                            },
                        },
                        block);
                }
            }

            void visit(Inlines &inlines)
            {
                for(auto &node : inlines)
                {
                    if(auto *image = std::get_if<Image>(&node))
                    {
                        if(m_options.images)
                        {
                            embed(*image);
                        }
                    }
                    else if(auto *emphasis = std::get_if<Emphasis>(&node))
                    {
                        visit(emphasis->children);
                    }
                    else if(auto *strong = std::get_if<Strong>(&node))
                    {
                        visit(strong->children);
                    }
                    else if(auto *link = std::get_if<Link>(&node))
                    {
                        visit(link->children);
                    }
                }
            }

        private:
            void embed(Image &image)
            {
                if(!is_local_path(image.source))
                {
                    return;
                }
                const auto path = m_base_directory / std::filesystem::path{ image.source };
                const auto type = mime_type(path);
                if(!type)
                {
                    m_warnings.push_back(std::format("{}: unknown image type, not embedded", path.string()));
                    return;
                }
                const auto bytes = read_file(path);
                if(!bytes)
                {
                    m_warnings.push_back(std::format("{}: cannot read image, not embedded", path.string()));
                    return;
                }
                image.source = std::format("data:{};base64,{}", *type, base64_encode(*bytes));
            }

            void embed(Widget &widget)
            {
                if(widget.kind != "pointcloud")
                {
                    return;
                }
                const auto source =
                    std::ranges::find(widget.attributes, std::string_view{ "src" }, &Attributes::value_type::first);
                if(source == widget.attributes.end() || !is_local_path(source->second))
                {
                    m_warnings.emplace_back("pointcloud without a local src, not embedded");
                    return;
                }
                const auto path = m_base_directory / std::filesystem::path{ source->second };

                auto max_points = default_max_points;
                if(const auto text = find_attribute(widget.attributes, "max-points"))
                {
                    if(const auto count = parse_count(*text))
                    {
                        max_points = *count;
                    }
                    else
                    {
                        m_warnings.push_back(std::format("{}: invalid max-points '{}'", path.string(), *text));
                    }
                }

                const auto bytes = read_file(path);
                if(!bytes)
                {
                    m_warnings.push_back(std::format("{}: cannot read point cloud, not embedded", path.string()));
                    return;
                }
                const auto packed = pack_ply(*bytes, max_points);
                if(!packed)
                {
                    m_warnings.push_back(std::format("{}: {}", path.string(), packed.error()));
                    return;
                }
                source->second =
                    std::format("data:application/vnd.slides-md.pointcloud;base64,{}", base64_encode(*packed));
            }

            const std::filesystem::path &m_base_directory;
            const EmbedOptions &m_options;
            std::vector<std::string> &m_warnings;
        };

    } // namespace

    void embed_assets(
        Document &document,
        const std::filesystem::path &base_directory,
        const EmbedOptions &options,
        std::vector<std::string> &warnings)
    {
        AssetEmbedder{ base_directory, options, warnings }.visit(document.blocks);
    }

} // namespace slides_md::cli
