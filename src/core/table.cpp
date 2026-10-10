#include "core/table.hpp"

#include "core/text.hpp"

namespace slides_md
{

    std::vector<std::string> split_table_row(std::string_view line)
    {
        line = trim(line);
        if(line.starts_with('|'))
        {
            line.remove_prefix(1);
        }
        if(line.ends_with('|') && !line.ends_with("\\|"))
        {
            line.remove_suffix(1);
        }

        std::vector<std::string> cells;
        std::string cell;
        for(std::size_t i = 0; i < line.size(); ++i)
        {
            const char c = line[i];
            if(c == '\\' && i + 1 < line.size() && line[i + 1] == '|')
            {
                cell += '|';
                ++i;
            }
            else if(c == '|')
            {
                cells.emplace_back(trim(cell));
                cell.clear();
            }
            else
            {
                cell += c;
            }
        }
        cells.emplace_back(trim(cell));
        return cells;
    }

    std::optional<std::vector<Alignment>> parse_delimiter_row(std::string_view line)
    {
        if(!line.contains('|'))
        {
            return std::nullopt;
        }
        std::vector<Alignment> alignments;
        for(const auto &cell : split_table_row(line))
        {
            std::string_view text = cell;
            const bool left = text.starts_with(':');
            const bool right = text.ends_with(':');
            if(left)
            {
                text.remove_prefix(1);
            }
            if(right && !text.empty())
            {
                text.remove_suffix(1);
            }
            if(text.empty() || text.find_first_not_of('-') != std::string_view::npos)
            {
                return std::nullopt;
            }
            if(left && right)
            {
                alignments.push_back(Alignment::center);
            }
            else if(left)
            {
                alignments.push_back(Alignment::left);
            }
            else if(right)
            {
                alignments.push_back(Alignment::right);
            }
            else
            {
                alignments.push_back(Alignment::none);
            }
        }
        return alignments;
    }

} // namespace slides_md
