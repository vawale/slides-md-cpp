#include "core/block_parser.hpp"

#include "core/fence.hpp"
#include "core/inline_parser.hpp"
#include "core/line_cursor.hpp"
#include "core/table.hpp"
#include "core/text.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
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

        constexpr std::size_t max_ordered_digits = 9;
        constexpr std::size_t max_spaces_after_marker = 4;

        // "- ", "* ", "+ ", "1. ", "1) ".
        struct ListMarker
        {
            bool ordered = false;
            char character = '-'; // bullet character, or '.' / ')' after the number
            std::size_t start = 1;
            std::size_t content_indent = 0; // columns from the container edge to the item content
        };

        constexpr bool same_list_type(const ListMarker &a, const ListMarker &b)
        {
            return a.ordered == b.ordered && a.character == b.character;
        }

        // Tries to read a list marker at the cursor and, on success, consumes it
        // together with the spaces before the item content.
        std::optional<ListMarker> parse_list_marker(LineCursor &cursor, bool interrupts_paragraph)
        {
            const auto indent = cursor.indent();
            if(indent > max_indent)
            {
                return std::nullopt;
            }
            auto next = cursor;
            next.skip_indent();
            const auto text = next.text_after_indent();

            ListMarker marker;
            std::size_t marker_width = 0;
            if(text.starts_with('-') || text.starts_with('+') || text.starts_with('*'))
            {
                marker.character = text.front();
                marker_width = 1;
            }
            else
            {
                const auto digits = std::min(text.find_first_not_of("0123456789"), text.size());
                if(digits == 0 || digits > max_ordered_digits || digits == text.size())
                {
                    return std::nullopt;
                }
                const char delimiter = text[digits];
                if(delimiter != '.' && delimiter != ')')
                {
                    return std::nullopt;
                }
                marker.ordered = true;
                marker.character = delimiter;
                marker.start = 0;
                for(const char digit : text.substr(0, digits))
                {
                    marker.start = marker.start * 10 + static_cast<std::size_t>(digit - '0');
                }
                marker_width = digits + 1;
            }

            // The marker must be followed by whitespace or the end of the line.
            const auto after = text.substr(marker_width);
            if(!after.empty() && !after.starts_with(' ') && !after.starts_with('\t'))
            {
                return std::nullopt;
            }
            next.advance(marker_width);

            // Only "1." or a non-empty bullet item may interrupt a paragraph.
            const bool empty_item = next.rest_is_blank();
            if(interrupts_paragraph && (empty_item || (marker.ordered && marker.start != 1)))
            {
                return std::nullopt;
            }

            // Content starts 1-4 columns after the marker. An empty first line or
            // more than 4 spaces means "one space": the rest belongs to the content.
            auto spaces = next.indent();
            if(empty_item || spaces > max_spaces_after_marker)
            {
                spaces = 1;
            }
            if(!empty_item)
            {
                next.skip_columns(spaces);
            }
            marker.content_indent = indent + marker_width + spaces;
            cursor = next;
            return marker;
        }

        // Consumes "> " (the space, or one column of a tab, is optional).
        bool consume_block_quote_marker(LineCursor &cursor)
        {
            if(cursor.indent() > max_indent || cursor.peek_nonspace() != '>')
            {
                return false;
            }
            cursor.skip_indent();
            cursor.advance(1);
            if(cursor.indent() > 0)
            {
                cursor.skip_columns(1);
            }
            return true;
        }

        enum class NodeKind
        {
            document,
            block_quote,
            list,
            list_item,
            paragraph,
            heading,
            code_block,
            table,
        };

        constexpr bool is_container(NodeKind kind)
        {
            return kind == NodeKind::document || kind == NodeKind::block_quote || kind == NodeKind::list
                   || kind == NodeKind::list_item;
        }

        // A block while parsing. Blocks stay "open" while later lines may still
        // add to them; the last child of an open container is the only one that
        // can be open.
        struct Node
        {
            NodeKind kind = NodeKind::document;
            Node *parent = nullptr;
            std::vector<std::unique_ptr<Node>> children;
            bool open = true;

            // list and list_item
            ListMarker marker;
            bool tight = true;          // list
            bool pending_blank = false; // list_item: a blank line was seen since its last block

            // leaves
            std::vector<std::string> lines; // paragraph
            std::optional<Heading> heading;
            Fence fence{};
            CodeBlock code;
            std::vector<Alignment> alignments;          // table
            std::vector<std::vector<std::string>> rows; // table: header row first
        };

        Node *last_open_child(Node &node)
        {
            if(node.children.empty() || !node.children.back()->open)
            {
                return nullptr;
            }
            return node.children.back().get();
        }

        void close(Node &node)
        {
            if(auto *child = last_open_child(node))
            {
                close(*child);
            }
            node.open = false;
        }

        void close_open_child(Node &node)
        {
            if(auto *child = last_open_child(node))
            {
                close(*child);
            }
        }

        class BlockParser
        {
        public:
            Document parse(std::string_view markdown)
            {
                for(const auto line : split_lines(markdown))
                {
                    process_line(line);
                }
                close(m_root); // an unclosed fence runs to the end of the slide
                return Document{ to_blocks(m_root) };
            }

        private:
            // ---- Phase 1: build the tree of blocks, one line at a time ----

            void process_line(std::string_view line)
            {
                LineCursor cursor{ line };

                // 1. Match the line against the chain of open containers.
                std::vector<Node *> matched{ &m_root };
                bool all_matched = true;
                for(auto *child = last_open_child(m_root); child != nullptr && is_container(child->kind);
                    child = last_open_child(*child))
                {
                    if(!continues(*child, cursor))
                    {
                        all_matched = false;
                        break;
                    }
                    matched.push_back(child);
                }
                Node *parent = matched.back();

                if(all_matched)
                {
                    if(auto *leaf = last_open_child(*parent); leaf != nullptr && leaf->kind == NodeKind::code_block)
                    {
                        add_code_line(*leaf, cursor);
                        return;
                    }
                }

                Node *const tip = deepest_open_block();
                const bool tip_is_paragraph = tip->kind == NodeKind::paragraph;
                // A new block "interrupts" a paragraph only if this line would
                // otherwise continue it (all containers matched). In an unmatched
                // sibling item, "2." can start a new item.
                const bool interrupts_paragraph = all_matched && tip_is_paragraph;
                bool unmatched_closed = all_matched;
                const auto close_unmatched = [&] {
                    if(!unmatched_closed)
                    {
                        close_open_child(*matched.back());
                        unmatched_closed = true;
                    }
                };

                // 2. Open new containers on the rest of the line.
                bool opened = false;
                while(true)
                {
                    if(consume_block_quote_marker(cursor))
                    {
                        close_unmatched();
                        parent = &add_child(lift_out_of_list(*parent), NodeKind::block_quote);
                    }
                    else if(auto marker = parse_list_marker(cursor, interrupts_paragraph && !opened))
                    {
                        close_unmatched();
                        parent = &add_list_item(*parent, *marker);
                    }
                    else
                    {
                        break;
                    }
                    opened = true;
                }

                // 3. Lazy continuation: "> a\nb" continues the quoted paragraph.
                const auto rest = cursor.rest();
                if(!opened && !all_matched && tip_is_paragraph && !is_blank(rest) && !parse_fence_opening(rest)
                   && !parse_atx_heading(rest))
                {
                    tip->lines.emplace_back(trim_start(rest));
                    return;
                }
                close_unmatched();

                // 4. Add the line to a leaf block.
                parent = &lift_out_of_list(*parent);
                if(is_blank(rest))
                {
                    close_open_child(*parent);
                    if(!opened)
                    {
                        mark_blank_line(*parent);
                    }
                }
                else if(auto fence = parse_fence_opening(rest))
                {
                    auto &node = add_child(*parent, NodeKind::code_block);
                    node.code.language = std::string{ fence->info.substr(0, fence->info.find_first_of(" \t")) };
                    node.code.info = std::string{ fence->info };
                    node.fence = *fence;
                    node.fence.info = {}; // points into `rest`, which is about to go away
                }
                else if(auto heading = parse_atx_heading(rest))
                {
                    auto &node = add_child(*parent, NodeKind::heading);
                    node.heading = std::move(*heading);
                    node.open = false;
                }
                else if(auto *table = last_open_child(*parent); table != nullptr && table->kind == NodeKind::table)
                {
                    table->rows.push_back(split_table_row(rest));
                }
                else if(
                    auto *paragraph = last_open_child(*parent);
                    paragraph != nullptr && paragraph->kind == NodeKind::paragraph)
                {
                    if(!try_start_table(*parent, rest))
                    {
                        paragraph->lines.emplace_back(trim_start(rest));
                    }
                }
                else
                {
                    add_child(*parent, NodeKind::paragraph).lines.emplace_back(trim_start(rest));
                }
            }

            // A delimiter row turns the paragraph's last line into a table header,
            // if both have the same number of cells. Earlier lines stay a paragraph.
            static bool try_start_table(Node &parent, std::string_view line)
            {
                auto alignments = parse_delimiter_row(line);
                auto &paragraph = *parent.children.back();
                if(!alignments)
                {
                    return false;
                }
                auto header = split_table_row(paragraph.lines.back());
                if(header.size() != alignments->size())
                {
                    return false;
                }

                paragraph.lines.pop_back();
                if(paragraph.lines.empty())
                {
                    parent.children.pop_back();
                }
                auto &table = add_child(parent, NodeKind::table);
                table.alignments = std::move(*alignments);
                table.rows.push_back(std::move(header));
                return true;
            }

            // Does `line` continue the open container `node`? Consumes its prefix if so.
            static bool continues(const Node &node, LineCursor &cursor)
            {
                switch(node.kind)
                {
                    case NodeKind::block_quote: return consume_block_quote_marker(cursor);
                    case NodeKind::list: return true; // decided by its items
                    case NodeKind::list_item:
                        if(cursor.rest_is_blank())
                        {
                            // An item can start with at most one blank line.
                            return !node.children.empty();
                        }
                        if(cursor.indent() >= node.marker.content_indent)
                        {
                            cursor.skip_columns(node.marker.content_indent);
                            return true;
                        }
                        return false;
                    default: return false;
                }
            }

            Node *deepest_open_block()
            {
                Node *node = &m_root;
                while(auto *child = last_open_child(*node))
                {
                    node = child;
                }
                return node;
            }

            // Only list items can be children of a list; anything else closes it.
            static Node &lift_out_of_list(Node &parent)
            {
                if(parent.kind != NodeKind::list)
                {
                    return parent;
                }
                close(parent);
                return *parent.parent;
            }

            static Node &add_child(Node &parent, NodeKind kind)
            {
                close_open_child(parent);

                // A blank line between two blocks of an item, or between two
                // items, makes the list loose.
                if(parent.kind == NodeKind::list_item && parent.pending_blank && !parent.children.empty())
                {
                    parent.parent->tight = false;
                }
                if(parent.kind == NodeKind::list && !parent.children.empty() && parent.children.back()->pending_blank)
                {
                    parent.tight = false;
                }
                // The new block consumes any blank line seen by enclosing items.
                for(auto *node = &parent; node != nullptr; node = node->parent)
                {
                    node->pending_blank = false;
                }

                auto child = std::make_unique<Node>();
                child->kind = kind;
                child->parent = &parent;
                parent.children.push_back(std::move(child));
                return *parent.children.back();
            }

            static Node &add_list_item(Node &parent, const ListMarker &marker)
            {
                Node *list = &parent;
                if(list->kind == NodeKind::list && !same_list_type(list->marker, marker))
                {
                    list = &lift_out_of_list(*list);
                }
                if(list->kind != NodeKind::list)
                {
                    list = &add_child(*list, NodeKind::list);
                    list->marker = marker;
                }
                auto &item = add_child(*list, NodeKind::list_item);
                item.marker = marker;
                return item;
            }

            static void mark_blank_line(Node &parent)
            {
                for(auto *node = &parent; node != nullptr; node = node->parent)
                {
                    if(node->kind == NodeKind::list_item)
                    {
                        node->pending_blank = true;
                    }
                }
            }

            static void add_code_line(Node &code, LineCursor &cursor)
            {
                if(is_fence_closing(cursor.rest(), code.fence))
                {
                    close(code);
                    return;
                }
                // Remove up to as many columns of indentation as the opening fence had.
                cursor.skip_columns(std::min(cursor.indent(), code.fence.indent));
                code.code.code += cursor.rest();
                code.code.code += '\n';
            }

            // ---- Phase 2: convert the finished tree into the AST ----

            static Blocks to_blocks(const Node &node)
            {
                Blocks blocks;
                blocks.reserve(node.children.size());
                for(const auto &child : node.children)
                {
                    blocks.push_back(to_block(*child));
                }
                return blocks;
            }

            static Block to_block(const Node &node)
            {
                switch(node.kind)
                {
                    case NodeKind::paragraph: return Paragraph{ parse_inlines(trim_end(join_lines(node.lines))) };
                    case NodeKind::heading: return *node.heading;
                    case NodeKind::code_block: return to_code_or_widget(node.code);
                    case NodeKind::table: return to_table(node);
                    case NodeKind::block_quote: return BlockQuote{ to_blocks(node) };
                    case NodeKind::list:
                    {
                        List list{
                            .ordered = node.marker.ordered,
                            .start = node.marker.start,
                            .tight = node.tight,
                            .items = {},
                        };
                        for(const auto &item : node.children)
                        {
                            list.items.push_back(ListItem{ to_blocks(*item) });
                        }
                        return list;
                    }
                    case NodeKind::document:
                    case NodeKind::list_item: break;
                }
                return Paragraph{}; // unreachable: documents and items are not blocks
            }

            // Fences whose language names a widget kind become widgets.
            static Block to_code_or_widget(const CodeBlock &code)
            {
                constexpr std::array<std::string_view, 1> widget_kinds{ "pointcloud" };
                if(std::ranges::find(widget_kinds, code.language) == widget_kinds.end())
                {
                    return code;
                }
                return Widget{
                    .kind = code.language,
                    .attributes = parse_attributes(std::string_view{ code.info }.substr(code.language.size())),
                };
            }

            static Table to_table(const Node &node)
            {
                const auto columns = node.alignments.size();
                // Missing cells are empty; extra cells are ignored.
                const auto to_cells = [columns](const std::vector<std::string> &row) {
                    std::vector<Inlines> cells(columns);
                    for(std::size_t i = 0; i < columns && i < row.size(); ++i)
                    {
                        cells.at(i) = parse_inlines(row.at(i));
                    }
                    return cells;
                };

                Table table{ .alignments = node.alignments, .header = to_cells(node.rows.front()), .rows = {} };
                for(const auto &row : node.rows | std::views::drop(1))
                {
                    table.rows.push_back(to_cells(row));
                }
                return table;
            }

            static std::string join_lines(const std::vector<std::string> &lines)
            {
                // Trailing spaces on inner lines are kept: they mark hard breaks.
                std::string text;
                for(const auto &line : lines)
                {
                    if(!text.empty())
                    {
                        text += '\n';
                    }
                    text += line;
                }
                return text;
            }

            Node m_root;
        };

    } // namespace

    Document parse_document(std::string_view markdown)
    {
        return BlockParser{}.parse(markdown);
    }

} // namespace slides_md
