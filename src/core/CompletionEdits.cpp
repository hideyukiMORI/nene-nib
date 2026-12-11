#include "CompletionEdits.hpp"

#include "EditsFit.hpp"
#include "LspDiagnostics.hpp"
#include "LspPosition.hpp"
#include "OffsetRange.hpp"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
// 範囲を今の本文の上へ写す。写した両端が同じ LSP の位置へ戻らない（切り詰めた）なら値なし。
[[nodiscard]] std::optional<OffsetRange> strict_range(const TextBuffer &text, const LspRange &range,
                                                      LspPositionEncoding encoding)
{
    const auto placed = lsp_range_to_offsets(text, range, encoding);
    if (!placed.has_value() ||
        lsp_position_of(text, placed.value().begin, encoding) != range.start ||
        lsp_position_of(text, placed.value().end, encoding) != range.end)
    {
        return std::nullopt;
    }
    return placed;
}

// 2 つの範囲が LSP の意味で重なるか（中が重なる・始まりが同じ）。
[[nodiscard]] bool overlapping(const OffsetRange &left, const OffsetRange &right) noexcept
{
    return left.begin == right.begin || (left.begin < right.end && right.begin < left.end);
}

// 追加の編集を写して始まりの順に並べる。写せない・互いに重なる列は値なし。
[[nodiscard]] std::optional<std::vector<VimBlockEdit>>
placed_additional(const TextBuffer &text, std::span<const LspTextEdit> additional,
                  LspPositionEncoding encoding)
{
    std::vector<VimBlockEdit> placed;
    placed.reserve(additional.size());
    for (const LspTextEdit &edit : additional)
    {
        const auto range = strict_range(text, edit.range, encoding);
        if (!range.has_value())
        {
            return std::nullopt;
        }
        placed.push_back(VimBlockEdit{.range = range.value(), .utf8 = edit.new_text});
    }
    std::ranges::sort(placed, [](const VimBlockEdit &left, const VimBlockEdit &right)
                      { return left.range.begin < right.range.begin; });
    for (std::size_t index = 1; index < placed.size(); ++index)
    {
        if (overlapping(placed[index - 1U].range, placed[index].range))
        {
            return std::nullopt;
        }
    }
    return placed;
}

// 追加の編集 1 つが本体に対して置ける所に在るか（本体の手前で終わる・fresh_from 以降で始まる）。
[[nodiscard]] bool beside_main(const OffsetRange &range, const OffsetRange &main,
                               std::optional<Offset> fresh_from) noexcept
{
    if (overlapping(range, main))
    {
        return false;
    }
    return !(main.begin < range.end) ||
           (fresh_from.has_value() && !(range.begin < fresh_from.value()));
}
} // namespace

std::optional<CompletionEditPlan> completion_edit_plan(const TextBuffer &text,
                                                       const CompletionEditRequest &request)
{
    const VimBlockEdit &main = request.main;
    auto placed = placed_additional(text, request.additional, request.encoding);
    if (!placed.has_value())
    {
        return std::nullopt;
    }
    CompletionEditPlan plan{.pieces = {}, .main_at = main.range.begin};
    plan.pieces.reserve(placed.value().size() + 1U);
    std::optional<std::size_t> main_index;
    for (VimBlockEdit &edit : placed.value())
    {
        if (!beside_main(edit.range, main.range, request.fresh_from))
        {
            return std::nullopt;
        }
        if (!main_index.has_value() && main.range.begin < edit.range.begin)
        {
            main_index = plan.pieces.size();
            plan.pieces.push_back(main);
        }
        plan.pieces.push_back(std::move(edit));
    }
    if (!main_index.has_value())
    {
        main_index = plan.pieces.size();
        plan.pieces.push_back(main);
    }
    if (!edits_fit(text, plan.pieces, request.limit))
    {
        return std::nullopt;
    }
    // 本体の手前の編集だけでずらす（本体が空の挿入でも自分の長さでずれない）。
    plan.main_at = offset_after_edits(
        std::span<const VimBlockEdit>{plan.pieces}.first(main_index.value()), main.range.begin);
    return plan;
}

Offset offset_after_edits(std::span<const VimBlockEdit> pieces, Offset at) noexcept
{
    const auto stop = std::ranges::find_if(pieces, [at](const VimBlockEdit &piece)
                                           { return at < piece.range.end; });
    std::size_t moved = at.value;
    for (const VimBlockEdit &piece : std::ranges::subrange(pieces.begin(), stop))
    {
        moved = moved + piece.utf8.size() - (piece.range.end.value - piece.range.begin.value);
    }
    // 消す・置き換える区間の中の位置は区間の始まりへ寄せる（#2266 のレビュー n4）。
    const std::size_t inside =
        stop != pieces.end() && stop->range.begin < at ? at.value - stop->range.begin.value : 0U;
    return Offset{moved - inside};
}

bool edits_remove_text(std::span<const LspTextEdit> edits) noexcept
{
    return std::ranges::any_of(edits, [](const LspTextEdit &edit)
                               { return !(edit.range.start == edit.range.end); });
}
} // namespace nenenib::core
