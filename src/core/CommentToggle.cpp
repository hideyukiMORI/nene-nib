#include "CommentToggle.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr char space = ' ';
constexpr char tab = '\t';

// 行頭の空白と Tab のバイト数（STL の検索を使わず歩く・ARC-003 の許可の表を増やさない）。
[[nodiscard]] std::size_t indent_bytes(std::string_view line) noexcept
{
    std::size_t index = 0;
    while (index < line.size() && (line.at(index) == space || line.at(index) == tab))
    {
        ++index;
    }
    return index;
}

[[nodiscard]] bool is_blank_line(std::string_view line) noexcept
{
    return indent_bytes(line) == line.size();
}

// ASCII の英字・数字・`_`（`REM` のように語で終わる記号の境の判定・追補 A2-3）。
[[nodiscard]] bool is_word_byte(char value) noexcept
{
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
           (value >= '0' && value <= '9') || value == '_';
}

[[nodiscard]] bool starts_line_comment(std::string_view rest, std::string_view token) noexcept
{
    if (!rest.starts_with(token))
    {
        return false;
    }
    if (!is_word_byte(token.back()) || rest.size() == token.size())
    {
        return true;
    }
    const char next = rest.at(token.size());
    return next == space || next == tab;
}

[[nodiscard]] bool is_commented(std::string_view line, const CommentTokens &tokens) noexcept
{
    const std::string_view rest = line.substr(indent_bytes(line));
    if (!tokens.line.empty())
    {
        return starts_line_comment(rest, tokens.line);
    }
    return rest.size() >= tokens.block_open.size() + tokens.block_close.size() &&
           rest.starts_with(tokens.block_open) && rest.ends_with(tokens.block_close);
}

// 付けるときに行頭へ入れる記号（行コメントか、ブロックの開き）。
[[nodiscard]] std::string_view head_token(const CommentTokens &tokens) noexcept
{
    return tokens.line.empty() ? tokens.block_open : tokens.line;
}

// 記号の終わり end の直後に空白が 1 つあれば、その後ろ（追補 A2-5）。
[[nodiscard]] std::size_t past_space(std::string_view line, std::size_t end) noexcept
{
    return end < line.size() && line.at(end) == space ? end + 1 : end;
}

// 外す編集（追補 A2-5）。閉じの直前の空白は、開きの外す区間と重ならないときだけ外す。
void push_removal(std::vector<CommentEdit> &edits, std::size_t index, std::string_view line,
                  const CommentTokens &tokens)
{
    const std::size_t open = indent_bytes(line);
    const std::size_t open_end = past_space(line, open + head_token(tokens).size());
    edits.push_back(CommentEdit{index, open, open_end, std::string{}});
    if (!tokens.line.empty())
    {
        return;
    }
    std::size_t close = line.size() - tokens.block_close.size();
    if (close > open_end && line.at(close - 1) == space)
    {
        --close;
    }
    edits.push_back(CommentEdit{index, close, line.size(), std::string{}});
}

// 付ける編集（追補 A2-4）。place は行の番号と入れる位置（いちばん浅い行頭の空白のバイト数）を持つ
// 空の挿入で、ブロックの言語は行の終わり line_end にも閉じを入れる。
void push_addition(std::vector<CommentEdit> &edits, CommentEdit place, std::size_t line_end,
                   const CommentTokens &tokens)
{
    const std::size_t index = place.line;
    place.text = std::string{head_token(tokens)};
    place.text.push_back(space);
    edits.push_back(std::move(place));
    if (!tokens.line.empty())
    {
        return;
    }
    std::string tail(1, space);
    tail.append(tokens.block_close);
    edits.push_back(CommentEdit{index, line_end, line_end, std::move(tail)});
}

// 空でない行のいちばん浅い行頭の空白のバイト数と、空でない行が全部コメントか（追補 A2-1・A2-2）。
// 空でない行が無ければ値なし。
using CommentScan = std::pair<std::size_t, bool>;

[[nodiscard]] std::optional<CommentScan> scanned(std::span<const std::string> lines,
                                                 const CommentTokens &tokens)
{
    std::optional<CommentScan> scan;
    for (const std::string &line : lines)
    {
        if (is_blank_line(line))
        {
            continue;
        }
        const std::size_t indent = indent_bytes(line);
        const bool commented = is_commented(line, tokens);
        scan = scan.has_value() ? CommentScan{std::min(scan.value().first, indent),
                                              scan.value().second && commented}
                                : CommentScan{indent, commented};
    }
    return scan;
}
} // namespace

std::vector<CommentEdit> comment_toggled(std::span<const std::string> lines,
                                         const CommentTokens &tokens)
{
    std::vector<CommentEdit> edits;
    const auto scan = scanned(lines, tokens);
    if (!scan.has_value())
    {
        return edits;
    }
    const auto [shallowest, all_commented] = scan.value();
    std::size_t index = 0;
    for (const std::string &line : lines)
    {
        const bool blank = is_blank_line(line);
        if (!blank && all_commented)
        {
            push_removal(edits, index, line, tokens);
        }
        else if (!blank)
        {
            push_addition(edits, CommentEdit{index, shallowest, shallowest, std::string{}},
                          line.size(), tokens);
        }
        ++index;
    }
    return edits;
}

std::vector<VimBlockEdit> comment_line_edits(const TextBuffer &text, LineNumber first,
                                             LineNumber last, const CommentTokens &tokens)
{
    std::vector<std::string> lines;
    lines.reserve(last.value - first.value + 1);
    for (std::size_t line = first.value; line <= last.value; ++line)
    {
        lines.push_back(text.line_text(LineNumber{line}));
    }
    std::vector<VimBlockEdit> placed;
    for (CommentEdit &edit : comment_toggled(lines, tokens))
    {
        const Offset start = text.line_start(LineNumber{first.value + edit.line});
        placed.push_back(VimBlockEdit{
            OffsetRange{Offset{start.value + edit.begin}, Offset{start.value + edit.end}},
            std::move(edit.text)});
    }
    return placed;
}

bool comment_edits_fit(const TextBuffer &text, std::span<const VimBlockEdit> edits,
                       std::size_t limit) noexcept
{
    std::size_t added = 0;
    std::size_t removed = 0;
    for (const VimBlockEdit &edit : edits)
    {
        added += edit.utf8.size();
        removed += edit.range.end.value - edit.range.begin.value;
    }
    const std::size_t kept = text.size_bytes() - removed;
    return kept <= limit && added <= limit - kept;
}
} // namespace nenenib::core
