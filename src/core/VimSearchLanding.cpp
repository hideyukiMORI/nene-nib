#include "VimSearchLanding.hpp"

#include "LineNumber.hpp"
#include "VimCharacterStep.hpp"
#include "VimSearch.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace nenenib::core
{
namespace
{
// at から amount 文字（負は手前）歩く。本文の端で止まったら、その位置を at に残して偽。
[[nodiscard]] bool walked(const TextBuffer &text, Offset &at, std::int64_t amount)
{
    const bool forward = amount > 0;
    for (std::int64_t left = forward ? amount : -amount; left > 0; --left)
    {
        const auto next =
            forward ? vim_incremented_to_text(text, at) : vim_decremented_to_text(text, at);
        if (!next.has_value())
        {
            // 前向きは最後の行の内容の終わり、後ろ向きは本文の先頭に残る（Vim の incl / decl）。
            at = forward ? text.line_end(text.position_of(at).line) : Offset{0};
            return false;
        }
        at = next.value();
    }
    return true;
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
    if (amount == 0)
    {
        return request;
    }
    Offset from = text.offset_of(request.from);
    if (!walked(text, from, -amount))
    {
        request.origin = amount > 0 ? VimMatchOrigin::before_text : VimMatchOrigin::after_text;
    }
    request.from = text.position_of(from);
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
    static_cast<void>(walked(text, hit, characters_of(offset)));
    return hit;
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
