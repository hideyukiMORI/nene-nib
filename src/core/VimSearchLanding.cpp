#include "VimSearchLanding.hpp"

#include "LineNumber.hpp"
#include "VimCharacterStep.hpp"
#include "VimSearch.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::core
{
namespace
{
// amount の向きの本文の端。前向きは最後の行の内容の終わり、後ろ向きは先頭（Vim の incl / decl）。
[[nodiscard]] Offset text_edge(const TextBuffer &text, std::int64_t amount)
{
    return amount > 0 ? text.line_end(LineNumber{text.line_count()}) : Offset{0};
}

// at から amount 文字（負は手前）歩いた位置。本文の端で止まれば空。1 歩は 1 バイト以上進むので、端
// までのバイト数を超える足しは歩かずに空と決まる（巨大な足しの費用を本文の大きさで止める・#2469）。
[[nodiscard]] std::optional<Offset> walked(const TextBuffer &text, Offset at, std::int64_t amount)
{
    const std::size_t room = amount > 0 ? text.size_bytes() - at.value : at.value;
    if (std::cmp_greater(amount > 0 ? amount : -amount, room))
    {
        return std::nullopt;
    }
    const auto step = amount > 0 ? &vim_incremented_to_text : &vim_decremented_to_text;
    std::optional<Offset> now = at;
    for (std::int64_t left = amount > 0 ? amount : -amount; left > 0 && now.has_value(); --left)
    {
        now = step(text, now.value());
    }
    return now;
}

// 文字の足し（行の足しと足し無しは 0）。
[[nodiscard]] std::int64_t characters_of(const std::optional<VimSearchOffset> &offset) noexcept
{
    return offset.has_value() && offset.value().kind != VimSearchOffsetKind::line
               ? offset.value().amount
               : 0;
}
} // namespace

VimMatchRequest vim_offset_request(const TextBuffer &text, VimMatchRequest request,
                                   const std::optional<VimSearchOffset> &offset)
{
    if (offset.has_value() && offset.value().kind == VimSearchOffsetKind::end)
    {
        request.edge = VimMatchEdge::end;
    }
    const std::int64_t amount = characters_of(offset);
    if (amount == 0 || request.origin == VimMatchOrigin::placed)
    {
        return request;
    }
    const auto from = walked(text, text.offset_of(request.from), -amount);
    if (!from.has_value())
    {
        request.origin = amount > 0 ? VimMatchOrigin::before_text : VimMatchOrigin::after_text;
    }
    request.from = text.position_of(from.value_or(text_edge(text, -amount)));
    return request;
}

Offset vim_offset_landed(const TextBuffer &text, Offset hit,
                         const std::optional<VimSearchOffset> &offset)
{
    if (offset.has_value() && offset.value().kind == VimSearchOffsetKind::line)
    {
        const auto last = static_cast<std::int64_t>(text.line_count());
        const auto line = static_cast<std::int64_t>(text.position_of(hit).line.value);
        const std::int64_t target = std::clamp<std::int64_t>(line + offset.value().amount, 1, last);
        return text.line_start(LineNumber{static_cast<std::size_t>(target)});
    }
    const std::int64_t amount = characters_of(offset);
    return walked(text, hit, amount).value_or(text_edge(text, amount));
}

std::expected<VimSearchLanding, VimSearchNoticeKind>
vim_find_landing(const TextBuffer &text, const VimPattern &pattern, const VimMatchRequest &request,
                 const std::optional<VimSearchOffset> &offset)
{
    const auto hit = vim_find_match(text, pattern, vim_offset_request(text, request, offset));
    if (!hit)
    {
        return std::unexpected(hit.error());
    }
    const Offset edge = text.offset_of(hit.value().position);
    return VimSearchLanding{vim_offset_landed(text, edge, offset), edge, hit.value().wrapped};
}
} // namespace nenenib::core
