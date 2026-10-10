#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace slides_md
{

    // Reads one line left to right while container prefixes ("> ", "- ",
    // indentation) are consumed. Whitespace is measured in columns with tab
    // stops of 4, and a tab can be consumed partially: the unused part is kept
    // as "virtual" spaces, as CommonMark requires (e.g. ">\tcode").
    class LineCursor
    {
    public:
        static constexpr std::size_t tab_stop = 4;

        explicit LineCursor(std::string_view line)
            : m_line{ line }
        {}

        // Columns of whitespace at the current position.
        [[nodiscard]] std::size_t indent() const
        {
            auto column = m_column + m_virtual_spaces;
            auto width = m_virtual_spaces;
            for(auto pos = m_pos; pos < m_line.size(); ++pos)
            {
                const auto step = whitespace_width(m_line[pos], column);
                if(step == 0)
                {
                    break;
                }
                width += step;
                column += step;
            }
            return width;
        }

        // First character after the current whitespace, or '\0' at end of line.
        [[nodiscard]] char peek_nonspace() const
        {
            const auto pos = m_line.find_first_not_of(" \t", m_pos);
            return pos == std::string_view::npos ? '\0' : m_line[pos];
        }

        [[nodiscard]] bool rest_is_blank() const
        {
            return m_line.find_first_not_of(" \t\r", m_pos) == std::string_view::npos;
        }

        // Unconsumed characters, starting right after the whitespace.
        [[nodiscard]] std::string_view text_after_indent() const
        {
            const auto pos = m_line.find_first_not_of(" \t", m_pos);
            return pos == std::string_view::npos ? std::string_view{} : m_line.substr(pos);
        }

        // Consumes up to `columns` columns of whitespace, splitting a tab if needed.
        void skip_columns(std::size_t columns)
        {
            const auto from_virtual = std::min(columns, m_virtual_spaces);
            m_virtual_spaces -= from_virtual;
            m_column += from_virtual;
            columns -= from_virtual;

            while(columns > 0 && m_pos < m_line.size())
            {
                const auto step = whitespace_width(m_line[m_pos], m_column);
                if(step == 0)
                {
                    break;
                }
                ++m_pos;
                if(step <= columns)
                {
                    m_column += step;
                    columns -= step;
                }
                else
                {
                    m_column += columns;
                    m_virtual_spaces = step - columns;
                    columns = 0;
                }
            }
        }

        void skip_indent()
        {
            skip_columns(indent());
        }

        // Consumes `count` non-whitespace characters (e.g. a '>' or list marker).
        // Call after skip_indent(), so no virtual spaces are pending.
        void advance(std::size_t count)
        {
            m_pos += count;
            m_column += count;
        }

        // The rest of the line, with any partially consumed tab as spaces.
        [[nodiscard]] std::string rest() const
        {
            std::string out(m_virtual_spaces, ' ');
            out += m_line.substr(std::min(m_pos, m_line.size()));
            return out;
        }

    private:
        // Width of a whitespace character at `column`; 0 for non-whitespace.
        static std::size_t whitespace_width(char c, std::size_t column)
        {
            if(c == ' ')
            {
                return 1;
            }
            if(c == '\t')
            {
                return tab_stop - column % tab_stop;
            }
            return 0;
        }

        std::string_view m_line;
        std::size_t m_pos = 0;
        std::size_t m_column = 0;
        std::size_t m_virtual_spaces = 0;
    };

} // namespace slides_md
