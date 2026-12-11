#include "JsoncText.hpp"

#include <cstddef>

namespace nenenib::core
{
namespace
{
constexpr std::string_view byte_order_mark = "\xEF\xBB\xBF";

// at から始まる文字列（at は開く `"`）の閉じる `"` の次。閉じていなければ text の大きさ。
[[nodiscard]] std::size_t string_end(std::string_view text, std::size_t at) noexcept
{
    for (std::size_t index = at + 1U; index < text.size(); ++index)
    {
        if (text[index] == '\\')
        {
            ++index;
        }
        else if (text[index] == '"')
        {
            return index + 1U;
        }
    }
    return text.size();
}

// at から始まるコメントの終わり（`//` は行の終わりの改行の前・`/*` は `*/` の次）。コメントで
// なければ at。閉じていない `/*` も at（そのまま残す）。
[[nodiscard]] std::size_t comment_end(std::string_view text, std::size_t at) noexcept
{
    if (at + 1U >= text.size() || text[at] != '/')
    {
        return at;
    }
    if (text[at + 1U] == '/')
    {
        std::size_t end = at + 2U;
        while (end < text.size() && text[end] != '\n' && text[end] != '\r')
        {
            ++end;
        }
        return end;
    }
    if (text[at + 1U] == '*')
    {
        const std::size_t close = text.find("*/", at + 2U);
        return close == std::string_view::npos ? at : close + 2U;
    }
    return at;
}

// [from, end) を空白にする（改行は残す）。
void blanked(std::string &out, std::size_t from, std::size_t end)
{
    for (std::size_t index = from; index < end; ++index)
    {
        if (out[index] != '\n' && out[index] != '\r')
        {
            out[index] = ' ';
        }
    }
}

[[nodiscard]] bool blank(char byte) noexcept
{
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

// コメントを空白にした本文で、at の `,` の後ろが空白だけを挟んで `}` か `]` か。
[[nodiscard]] bool trailing_comma(std::string_view text, std::size_t at) noexcept
{
    std::size_t next = at + 1U;
    while (next < text.size() && blank(text[next]))
    {
        ++next;
    }
    return next < text.size() && (text[next] == '}' || text[next] == ']');
}

// コメントを空白にする（1 回目）。
void blank_comments(std::string &out)
{
    std::size_t index = 0;
    while (index < out.size())
    {
        if (out[index] == '"')
        {
            index = string_end(out, index);
            continue;
        }
        const std::size_t end = comment_end(out, index);
        if (end > index)
        {
            blanked(out, index, end);
            index = end;
            continue;
        }
        ++index;
    }
}

// 末尾の `,` を空白にする（2 回目・コメントはもう空白）。
void blank_trailing_commas(std::string &out)
{
    std::size_t index = 0;
    while (index < out.size())
    {
        if (out[index] == '"')
        {
            index = string_end(out, index);
            continue;
        }
        if (out[index] == ',' && trailing_comma(out, index))
        {
            out[index] = ' ';
        }
        ++index;
    }
}
} // namespace

std::string json_of_jsonc(std::string_view text)
{
    std::string out(text);
    if (out.starts_with(byte_order_mark))
    {
        out.replace(0, byte_order_mark.size(), byte_order_mark.size(), ' ');
    }
    blank_comments(out);
    blank_trailing_commas(out);
    return out;
}
} // namespace nenenib::core
