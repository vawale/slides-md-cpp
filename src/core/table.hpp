#pragma once

#include "core/ast.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace slides_md
{

    // Splits a GFM table row into trimmed cell texts. Leading and trailing
    // pipes are optional; "\|" is a literal pipe inside a cell (also inside
    // code spans).
    [[nodiscard]] std::vector<std::string> split_table_row(std::string_view line);

    // Parses a delimiter row such as "| --- | :-: | --: |" into column
    // alignments. Each cell is ":?-+:?"; a row without any pipe is rejected so
    // that a lone "---" never starts a table.
    [[nodiscard]] std::optional<std::vector<Alignment>> parse_delimiter_row(std::string_view line);

} // namespace slides_md
