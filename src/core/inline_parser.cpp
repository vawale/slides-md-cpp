#include "core/inline_parser.hpp"

#include "core/text.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <list>
#include <optional>
#include <utility>

namespace slides_md
{
    namespace
    {

        constexpr bool is_ascii_punctuation(char c)
        {
            return (c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') || (c >= '{' && c <= '~');
        }

        constexpr bool is_unicode_whitespace(char c)
        {
            // Bytes >= 0x80 (non-ASCII UTF-8) are treated as ordinary characters.
            return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
        }

        // A run of '*' or '_' that may open and/or close emphasis.
        struct Delimiter
        {
            std::list<Inline>::iterator node; // Text node holding the remaining run characters
            char character;
            std::size_t length;
            std::size_t original_length;
            bool can_open;
            bool can_close;
            bool active = true;
        };

        // CommonMark "rule of 3": a delimiter that can both open and close cannot
        // pair with another if the sum of their lengths is a multiple of 3, unless
        // both lengths are multiples of 3.
        constexpr bool violates_rule_of_three(const Delimiter &opener, const Delimiter &closer)
        {
            return (opener.can_close || closer.can_open) && (opener.original_length + closer.original_length) % 3 == 0
                   && (opener.original_length % 3 != 0 || closer.original_length % 3 != 0);
        }

        // Merges adjacent Text nodes and drops empty ones, recursively.
        void normalize(Inlines &nodes)
        {
            Inlines result;
            result.reserve(nodes.size());
            for(auto &node : nodes)
            {
                if(const auto *text = std::get_if<Text>(&node))
                {
                    if(text->text.empty())
                    {
                        continue;
                    }
                    if(!result.empty())
                    {
                        if(auto *previous = std::get_if<Text>(&result.back()))
                        {
                            previous->text += text->text;
                            continue;
                        }
                    }
                }
                else if(auto *emphasis = std::get_if<Emphasis>(&node))
                {
                    normalize(emphasis->children);
                }
                else if(auto *strong = std::get_if<Strong>(&node))
                {
                    normalize(strong->children);
                }
                else if(auto *link = std::get_if<Link>(&node))
                {
                    normalize(link->children);
                }
                else if(auto *image = std::get_if<Image>(&node))
                {
                    normalize(image->alt);
                }
                result.push_back(std::move(node));
            }
            nodes = std::move(result);
        }

        // An unmatched "[" or "![" waiting for its "]".
        struct Bracket
        {
            std::list<Inline>::iterator node; // Text node holding "[" or "!["
            std::size_t delimiter_bottom;     // m_delimiters.size() when the bracket was opened
            bool image;
            bool active = true; // links cannot contain links: earlier "[" are deactivated
        };

        // Destination and optional title of an inline link: "(dest "title")".
        struct LinkTarget
        {
            std::string destination;
            std::string title;
            std::size_t end; // position just past the closing ')'
        };

        // Removes backslash escapes before ASCII punctuation.
        std::string unescape(std::string_view text)
        {
            std::string out;
            out.reserve(text.size());
            for(std::size_t i = 0; i < text.size(); ++i)
            {
                if(text[i] == '\\' && i + 1 < text.size() && is_ascii_punctuation(text[i + 1]))
                {
                    ++i;
                }
                out += text[i];
            }
            return out;
        }

        constexpr bool is_ascii_alpha(char c)
        {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        }

        constexpr bool is_ascii_alphanumeric(char c)
        {
            return is_ascii_alpha(c) || (c >= '0' && c <= '9');
        }

        constexpr bool is_ascii_control_or_space(char c)
        {
            return static_cast<unsigned char>(c) <= 0x20 || c == 0x7f;
        }

        class InlineParser
        {
        public:
            explicit InlineParser(std::string_view text)
                : m_text{ text }
            {}

            Inlines parse()
            {
                while(m_pos < m_text.size())
                {
                    switch(const char c = m_text[m_pos])
                    {
                        case '\\': parse_backslash(); break;
                        case '`': parse_code_span(); break;
                        case '*':
                        case '_': parse_delimiter_run(c); break;
                        case '\n': parse_line_break(); break;
                        case '[': open_bracket(false); break;
                        case '!':
                            if(char_at(m_pos + 1) == '[')
                            {
                                open_bracket(true);
                            }
                            else
                            {
                                m_pending += c;
                                ++m_pos;
                            }
                            break;
                        case ']': close_bracket(); break;
                        case '<': parse_autolink(); break;
                        default:
                            m_pending += c;
                            ++m_pos;
                            break;
                    }
                }
                flush_text();
                process_emphasis(0);

                Inlines result{ std::make_move_iterator(m_nodes.begin()), std::make_move_iterator(m_nodes.end()) };
                normalize(result);
                return result;
            }

        private:
            [[nodiscard]] char char_at(std::size_t pos) const
            {
                return pos < m_text.size() ? m_text[pos] : '\0';
            }

            [[nodiscard]] std::size_t run_length(std::size_t pos, char c) const
            {
                const auto end = m_text.find_first_not_of(c, pos);
                return (end == std::string_view::npos ? m_text.size() : end) - pos;
            }

            void flush_text()
            {
                if(!m_pending.empty())
                {
                    m_nodes.emplace_back(Text{ std::exchange(m_pending, {}) });
                }
            }

            void parse_backslash()
            {
                const char next = char_at(m_pos + 1);
                if(next == '\n')
                {
                    flush_text();
                    m_nodes.emplace_back(HardBreak{});
                    m_pos += 2;
                    skip_leading_spaces();
                }
                else if(is_ascii_punctuation(next))
                {
                    m_pending += next;
                    m_pos += 2;
                }
                else
                {
                    m_pending += '\\';
                    ++m_pos;
                }
            }

            // A line ending preceded by two or more spaces is a hard break,
            // otherwise a soft break. Trailing spaces are never rendered.
            void parse_line_break()
            {
                const auto content_end = m_pending.find_last_not_of(' ');
                const auto kept = content_end == std::string::npos ? 0 : content_end + 1;
                const auto trailing_spaces = m_pending.size() - kept;
                m_pending.resize(kept);
                flush_text();
                if(trailing_spaces >= 2)
                {
                    m_nodes.emplace_back(HardBreak{});
                }
                else
                {
                    m_nodes.emplace_back(SoftBreak{});
                }
                ++m_pos;
                skip_leading_spaces();
            }

            void skip_leading_spaces()
            {
                while(char_at(m_pos) == ' ')
                {
                    ++m_pos;
                }
            }

            // A backtick run opens a code span closed by the next run of exactly
            // the same length. Without a match the backticks are literal text.
            void parse_code_span()
            {
                const auto opening_length = run_length(m_pos, '`');
                const auto content_begin = m_pos + opening_length;

                for(auto search = content_begin;;)
                {
                    const auto closing = m_text.find('`', search);
                    if(closing == std::string_view::npos)
                    {
                        m_pending.append(opening_length, '`');
                        m_pos = content_begin;
                        return;
                    }
                    const auto closing_length = run_length(closing, '`');
                    if(closing_length == opening_length)
                    {
                        std::string code{ m_text.substr(content_begin, closing - content_begin) };
                        std::ranges::replace(code, '\n', ' ');
                        if(code.size() >= 2 && code.front() == ' ' && code.back() == ' '
                           && code.find_first_not_of(' ') != std::string::npos)
                        {
                            code = code.substr(1, code.size() - 2);
                        }
                        flush_text();
                        m_nodes.emplace_back(CodeSpan{ std::move(code) });
                        m_pos = closing + closing_length;
                        return;
                    }
                    search = closing + closing_length;
                }
            }

            // Classifies a delimiter run as left/right-flanking and records it on
            // the delimiter stack; matching happens later in process_emphasis().
            void parse_delimiter_run(char c)
            {
                const auto length = run_length(m_pos, c);
                const auto after_pos = m_pos + length;
                // Start and end of input count as whitespace.
                const char before = m_pos == 0 ? '\n' : m_text[m_pos - 1];
                const char after = after_pos >= m_text.size() ? '\n' : m_text[after_pos];

                const bool before_whitespace = is_unicode_whitespace(before);
                const bool after_whitespace = is_unicode_whitespace(after);
                const bool before_punctuation = is_ascii_punctuation(before);
                const bool after_punctuation = is_ascii_punctuation(after);

                const bool left_flanking =
                    !after_whitespace && (!after_punctuation || before_whitespace || before_punctuation);
                const bool right_flanking =
                    !before_whitespace && (!before_punctuation || after_whitespace || after_punctuation);

                bool can_open = left_flanking;
                bool can_close = right_flanking;
                if(c == '_')
                {
                    // Underscores are stricter, so snake_case_words stay literal.
                    can_open = left_flanking && (!right_flanking || before_punctuation);
                    can_close = right_flanking && (!left_flanking || after_punctuation);
                }

                flush_text();
                m_nodes.emplace_back(Text{ std::string(length, c) });
                m_delimiters.push_back(
                    Delimiter{
                        .node = std::prev(m_nodes.end()),
                        .character = c,
                        .length = length,
                        .original_length = length,
                        .can_open = can_open,
                        .can_close = can_close,
                    });
                m_pos = after_pos;
            }

            void open_bracket(bool image)
            {
                flush_text();
                m_nodes.emplace_back(Text{ image ? "![" : "[" });
                m_brackets.push_back(
                    Bracket{
                        .node = std::prev(m_nodes.end()),
                        .delimiter_bottom = m_delimiters.size(),
                        .image = image,
                    });
                m_pos += image ? 2 : 1;
            }

            // CommonMark "look for link or image": pair "]" with the nearest
            // opener and, if an inline link target follows, build the node.
            void close_bracket()
            {
                ++m_pos; // past ']'
                if(m_brackets.empty())
                {
                    m_pending += ']';
                    return;
                }
                const auto opener = m_brackets.back();
                m_brackets.pop_back();
                auto target = opener.active ? parse_link_target(m_pos) : std::nullopt;
                if(!target)
                {
                    m_pending += ']';
                    return;
                }

                flush_text();
                // Emphasis inside the brackets is resolved before the children move.
                process_emphasis(opener.delimiter_bottom);
                Inlines children{ std::make_move_iterator(std::next(opener.node)),
                                  std::make_move_iterator(m_nodes.end()) };
                m_nodes.erase(std::next(opener.node), m_nodes.end());
                if(opener.image)
                {
                    *opener.node = Image{
                        .source = std::move(target->destination),
                        .title = std::move(target->title),
                        .alt = std::move(children),
                    };
                }
                else
                {
                    *opener.node = Link{
                        .destination = std::move(target->destination),
                        .title = std::move(target->title),
                        .children = std::move(children),
                    };
                    for(auto &bracket : m_brackets)
                    {
                        if(!bracket.image)
                        {
                            bracket.active = false;
                        }
                    }
                }
                m_pos = target->end;
            }

            void skip_whitespace(std::size_t &pos) const
            {
                while(pos < m_text.size() && is_unicode_whitespace(m_text[pos]))
                {
                    ++pos;
                }
            }

            // Parses "(destination "title")" starting at `pos`.
            [[nodiscard]] std::optional<LinkTarget> parse_link_target(std::size_t pos) const
            {
                if(char_at(pos) != '(')
                {
                    return std::nullopt;
                }
                ++pos;
                skip_whitespace(pos);

                LinkTarget target{};
                if(char_at(pos) == '<')
                {
                    // <destination with spaces>
                    const auto begin = ++pos;
                    while(pos < m_text.size() && m_text[pos] != '>' && m_text[pos] != '<' && m_text[pos] != '\n')
                    {
                        pos += (m_text[pos] == '\\' && pos + 1 < m_text.size()) ? 2U : 1U;
                    }
                    if(char_at(pos) != '>')
                    {
                        return std::nullopt;
                    }
                    target.destination = unescape(m_text.substr(begin, pos - begin));
                    ++pos;
                }
                else
                {
                    // Bare destination: no spaces or control characters, balanced parentheses.
                    const auto begin = pos;
                    std::size_t depth = 0;
                    while(pos < m_text.size() && !is_ascii_control_or_space(m_text[pos]))
                    {
                        const char c = m_text[pos];
                        if(c == '\\' && is_ascii_punctuation(char_at(pos + 1)))
                        {
                            pos += 2;
                            continue;
                        }
                        if(c == '(')
                        {
                            ++depth;
                        }
                        else if(c == ')')
                        {
                            if(depth == 0)
                            {
                                break;
                            }
                            --depth;
                        }
                        ++pos;
                    }
                    if(depth != 0)
                    {
                        return std::nullopt;
                    }
                    target.destination = unescape(m_text.substr(begin, pos - begin));
                }

                const auto before_title = pos;
                skip_whitespace(pos);
                const char quote = char_at(pos);
                if(pos > before_title && (quote == '"' || quote == '\'' || quote == '('))
                {
                    const char closing = quote == '(' ? ')' : quote;
                    const auto begin = ++pos;
                    while(pos < m_text.size() && m_text[pos] != closing)
                    {
                        if(quote == '(' && m_text[pos] == '(')
                        {
                            return std::nullopt;
                        }
                        pos += (m_text[pos] == '\\' && pos + 1 < m_text.size()) ? 2U : 1U;
                    }
                    if(char_at(pos) != closing)
                    {
                        return std::nullopt;
                    }
                    target.title = unescape(m_text.substr(begin, pos - begin));
                    ++pos;
                    skip_whitespace(pos);
                }

                if(char_at(pos) != ')')
                {
                    return std::nullopt;
                }
                target.end = pos + 1;
                return target;
            }

            // URI autolink: "<scheme:rest>", scheme is 2-32 chars [A-Za-z][A-Za-z0-9+.-]*.
            void parse_autolink()
            {
                constexpr std::size_t min_scheme = 2;
                constexpr std::size_t max_scheme = 32;

                auto pos = m_pos + 1;
                const auto scheme_begin = pos;
                if(is_ascii_alpha(char_at(pos)))
                {
                    ++pos;
                    while(is_ascii_alphanumeric(char_at(pos)) || char_at(pos) == '+' || char_at(pos) == '.'
                          || char_at(pos) == '-')
                    {
                        ++pos;
                    }
                }
                const auto scheme_length = pos - scheme_begin;
                if(scheme_length >= min_scheme && scheme_length <= max_scheme && char_at(pos) == ':')
                {
                    while(pos < m_text.size() && m_text[pos] != '>' && m_text[pos] != '<'
                          && !is_ascii_control_or_space(m_text[pos]))
                    {
                        ++pos;
                    }
                    if(char_at(pos) == '>')
                    {
                        const std::string uri{ m_text.substr(scheme_begin, pos - scheme_begin) };
                        flush_text();
                        m_nodes.emplace_back(Link{ .destination = uri, .title = {}, .children = { Text{ uri } } });
                        m_pos = pos + 1;
                        return;
                    }
                }
                m_pending += '<';
                ++m_pos;
            }

            // Lower bound for opener searches, keyed by delimiter character,
            // whether the closer can open, and closer length mod 3.
            static std::size_t bottom_key(const Delimiter &closer)
            {
                return (closer.character == '_' ? 6U : 0U) + (closer.can_open ? 3U : 0U) + closer.original_length % 3;
            }

            [[nodiscard]] std::optional<std::size_t> find_opener(std::size_t closer_index, std::size_t bottom) const
            {
                const auto &closer = m_delimiters.at(closer_index);
                for(auto i = closer_index; i > bottom; --i)
                {
                    const auto &opener = m_delimiters.at(i - 1);
                    if(opener.active && opener.length > 0 && opener.can_open && opener.character == closer.character
                       && !violates_rule_of_three(opener, closer))
                    {
                        return i - 1;
                    }
                }
                return std::nullopt;
            }

            // CommonMark "process emphasis": walk closers left to right, pair each
            // with the nearest matching opener, and wrap the nodes between them.
            void process_emphasis(std::size_t stack_bottom)
            {
                std::array<std::size_t, 12> openers_bottom{};
                openers_bottom.fill(stack_bottom);

                for(auto closer_index = stack_bottom; closer_index < m_delimiters.size();)
                {
                    auto &closer = m_delimiters.at(closer_index);
                    if(!closer.active || !closer.can_close || closer.length == 0)
                    {
                        ++closer_index;
                        continue;
                    }

                    const auto key = bottom_key(closer);
                    const auto opener_index = find_opener(closer_index, openers_bottom.at(key));
                    if(!opener_index)
                    {
                        openers_bottom.at(key) = closer_index;
                        if(!closer.can_open)
                        {
                            closer.active = false;
                        }
                        ++closer_index;
                        continue;
                    }

                    auto &opener = m_delimiters.at(*opener_index);
                    const std::size_t used = (opener.length >= 2 && closer.length >= 2) ? 2 : 1;
                    opener.length -= used;
                    closer.length -= used;
                    std::get<Text>(*opener.node).text.resize(opener.length);
                    std::get<Text>(*closer.node).text.resize(closer.length);

                    const auto first_child = std::next(opener.node);
                    Inlines children{ std::make_move_iterator(first_child), std::make_move_iterator(closer.node) };
                    m_nodes.erase(first_child, closer.node);
                    if(used == 2)
                    {
                        m_nodes.insert(closer.node, Strong{ std::move(children) });
                    }
                    else
                    {
                        m_nodes.insert(closer.node, Emphasis{ std::move(children) });
                    }

                    // Delimiters between the pair can no longer match anything.
                    for(auto i = *opener_index + 1; i < closer_index; ++i)
                    {
                        m_delimiters.at(i).active = false;
                    }
                    if(opener.length == 0)
                    {
                        opener.active = false;
                    }
                    if(closer.length == 0)
                    {
                        closer.active = false;
                        ++closer_index;
                    }
                }

                // Everything above the bottom is resolved; leftovers are literal text.
                for(auto i = stack_bottom; i < m_delimiters.size(); ++i)
                {
                    m_delimiters.at(i).active = false;
                }
            }

            std::string_view m_text;
            std::size_t m_pos = 0;
            std::string m_pending;
            std::list<Inline> m_nodes; // list: delimiter iterators stay valid while splicing
            std::vector<Delimiter> m_delimiters;
            std::vector<Bracket> m_brackets;
        };

    } // namespace

    Inlines parse_inlines(std::string_view text)
    {
        return InlineParser{ text }.parse();
    }

} // namespace slides_md
