#include "PaneOffsets.hpp"

#include "EditAdjust.hpp"
#include "LineNumber.hpp"
#include "OffsetRange.hpp"
#include "VimCharacterBoundary.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::core
{
namespace
{
// UTF-8 の続きのバイト（10xxxxxx）。
[[nodiscard]] constexpr bool continuation_byte(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

// text の中の at を Vim の 1 文字の頭へ寄せる（頭ならそのまま）。コードポイントの途中なら、まず
// そのコードポイントの頭へ戻す。
[[nodiscard]] std::size_t character_head(std::string_view text, std::size_t at) noexcept
{
    while (at > 0 && at < text.size() && continuation_byte(text[at]))
    {
        --at;
    }
    if (at == 0 || at >= text.size() || !vim_character_continues(text, Offset{at}))
    {
        return at;
    }
    return vim_character_start(text, Offset{at}).value;
}

// 消す本文がある 1 つの置き換えの中（始まりを含む）の at。placed は編集の後の置き換えの頭。
[[nodiscard]] Offset through_piece(Offset at, OffsetRange range, std::string_view inserted,
                                   Offset placed) noexcept
{
    const std::size_t relative = at.value - range.begin.value;
    if (relative == 0 || inserted.empty())
    {
        return placed;
    }
    const std::size_t kept = relative < inserted.size()
                                 ? character_head(inserted, relative)
                                 : vim_character_start(inserted, Offset{inserted.size()}).value;
    return Offset{placed.value + kept};
}

// 2 つの行の頭の同じバイトの長さ。コードポイントの途中で切らない。
[[nodiscard]] std::size_t same_head(std::string_view removed, std::string_view inserted) noexcept
{
    const auto [left, right] = std::ranges::mismatch(removed, inserted);
    auto head = static_cast<std::size_t>(left - removed.begin());
    while (head > 0 && ((head < removed.size() && continuation_byte(removed[head])) ||
                        (head < inserted.size() && continuation_byte(inserted[head]))))
    {
        --head;
    }
    return head;
}

// 頭を除いた残りの尾の同じバイトの長さ。尾の始まりをコードポイントの途中にしない。
[[nodiscard]] std::size_t same_tail(std::string_view removed, std::string_view inserted) noexcept
{
    std::size_t tail = 0;
    while (tail < removed.size() && tail < inserted.size() &&
           removed[removed.size() - 1 - tail] == inserted[inserted.size() - 1 - tail])
    {
        ++tail;
    }
    while (tail > 0 &&
           ((tail < removed.size() && continuation_byte(removed[removed.size() - tail])) ||
            (tail < inserted.size() && continuation_byte(inserted[inserted.size() - tail]))))
    {
        --tail;
    }
    return tail;
}

// line の行の、編集の区間 [first, last) に掛かる半開区間（改行を含む）。
[[nodiscard]] OffsetRange line_part(const TextBuffer &text, LineNumber line, Offset first,
                                    Offset last) noexcept
{
    return OffsetRange{std::max(text.line_start(line), first),
                       std::min(text.line_terminator_end(line), last)};
}
} // namespace

std::optional<Offset> offset_at_piece(Offset at, OffsetRange range, std::string_view inserted,
                                      Offset placed)
{
    if (at < range.begin)
    {
        return Offset{at.value + placed.value - range.begin.value};
    }
    if (range.begin != range.end && at < range.end)
    {
        return through_piece(at, range, inserted, placed);
    }
    return std::nullopt;
}

Offset offset_after_pieces(std::span<const VimBlockEdit> pieces, Offset at)
{
    std::size_t added = 0;
    std::size_t removed = 0;
    for (const VimBlockEdit &piece : pieces)
    {
        const auto landed = offset_at_piece(at, piece.range, piece.utf8,
                                            Offset{piece.range.begin.value + added - removed});
        if (landed.has_value())
        {
            return landed.value();
        }
        added += piece.utf8.size();
        removed += piece.range.end.value - piece.range.begin.value;
    }
    return Offset{at.value + added - removed};
}

Offset offset_after_line_edit(const TextBuffer &before, const TextBuffer &after, const Edit &edit,
                              Offset at)
{
    const Offset removed_end{edit.at.value + edit.removed.size()};
    if (at < edit.at || !(at < removed_end) || before.line_count() != after.line_count())
    {
        return offset_after_edit(at, edit);
    }
    const LineNumber line = before.line_containing(at);
    const OffsetRange old_part = line_part(before, line, edit.at, removed_end);
    const OffsetRange new_part =
        line_part(after, line, edit.at, Offset{edit.at.value + edit.inserted.size()});
    const std::string old_text = before.text_range(old_part.begin, old_part.end);
    const std::string new_text = after.text_range(new_part.begin, new_part.end);
    const std::size_t head = same_head(old_text, new_text);
    const std::size_t tail =
        same_tail(std::string_view{old_text}.substr(head), std::string_view{new_text}.substr(head));
    // 行の頭からの相対の位置で、違う所の 1 つの置き換えを通す。
    const std::array changed{VimBlockEdit{
        OffsetRange{Offset{head}, Offset{old_text.size() - tail}},
        std::string(std::string_view{new_text}.substr(head, new_text.size() - head - tail))}};
    const Offset relative = offset_after_pieces(changed, Offset{at.value - old_part.begin.value});
    return Offset{new_part.begin.value + relative.value};
}
} // namespace nenenib::core
