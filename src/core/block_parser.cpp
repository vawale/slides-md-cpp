#include "core/block_parser.hpp"

#include "core/inline_parser.hpp"
#include "core/text.hpp"

#include <optional>
#include <string>
#include <vector>

namespace slides_md
{
    namespace
    {

        constexpr std::size_t max_indent = 3;
        constexpr std::size_t max_heading_level = 6;

        // "# Title", "## Title ##": 0-3 spaces indent, 1-6 '#', then a space or
        // end of line. An optional closing run of '#' preceded by a space is removed.
        std::optional<Heading> parse_atx_heading(std::string_view line)
        {
            const auto indent = line.find_first_not_of(' ');
            if(indent > max_indent) // also covers npos (blank line)
            {
                return std::nullopt;
            }
            auto rest = line.substr(indent);
            const auto level = std::min(rest.find_first_not_of('#'), rest.size());
            if(level == 0 || level > max_heading_level)
            {
                return std::nullopt;
            }
            rest.remove_prefix(level);
            if(!rest.empty() && !rest.starts_with(' ') && !rest.starts_with('\t'))
            {
                return std::nullopt;
            }

            rest = trim(rest);
            const auto content_end = rest.find_last_not_of('#');
            if(content_end == std::string_view::npos)
            {
                rest = {};
            }
            else if(content_end + 1 < rest.size())
            {
                const auto before_closing = rest.substr(0, content_end + 1);
                if(before_closing.ends_with(' ') || before_closing.ends_with('\t'))
                {
                    rest = trim_end(before_closing);
                }
            }
            return Heading{ .level = level, .content = parse_inlines(rest) };
        }

        class BlockParser
        {
        public:
            Document parse(std::string_view markdown)
            {
                for(const auto line : split_lines(markdown))
                {
                    if(is_blank(line))
                    {
                        close_paragraph();
                    }
                    else if(auto heading = parse_atx_heading(line))
                    {
                        close_paragraph();
                        m_document.blocks.emplace_back(std::move(*heading));
                    }
                    else
                    {
                        m_paragraph_lines.push_back(trim_start(line));
                    }
                }
                close_paragraph();
                return std::move(m_document);
            }

        private:
            void close_paragraph()
            {
                if(m_paragraph_lines.empty())
                {
                    return;
                }
                // Trailing spaces on inner lines are kept: they mark hard breaks.
                std::string text;
                for(const auto line : m_paragraph_lines)
                {
                    if(!text.empty())
                    {
                        text += '\n';
                    }
                    text += line;
                }
                m_paragraph_lines.clear();
                m_document.blocks.emplace_back(Paragraph{ parse_inlines(trim_end(text)) });
            }

            Document m_document;
            std::vector<std::string_view> m_paragraph_lines;
        };

    } // namespace

    Document parse_document(std::string_view markdown)
    {
        return BlockParser{}.parse(markdown);
    }

} // namespace slides_md
