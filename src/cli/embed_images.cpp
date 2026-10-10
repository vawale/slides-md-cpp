#include "cli/embed_images.hpp"

#include "cli/base64.hpp"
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
            const auto *const match =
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

        class ImageEmbedder
        {
        public:
            ImageEmbedder(const std::filesystem::path &base_directory, std::vector<std::string> &warnings)
                : m_base_directory{ base_directory }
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
                        embed(*image);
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
                if(image.source.empty() || has_url_scheme(image.source) || image.source.starts_with("//"))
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

            const std::filesystem::path &m_base_directory;
            std::vector<std::string> &m_warnings;
        };

    } // namespace

    void
    embed_images(Document &document, const std::filesystem::path &base_directory, std::vector<std::string> &warnings)
    {
        ImageEmbedder{ base_directory, warnings }.visit(document.blocks);
    }

} // namespace slides_md::cli
