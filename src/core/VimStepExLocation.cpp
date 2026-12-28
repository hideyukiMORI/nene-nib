// 検索（`/pat/` `?pat?` `\/` `\?` `\&`）と `;` を含む Ex の範囲を歩いて行に解く（ADR 0168 の追補・
// #2084 #2343・Vim の parse_cmd_range と get_address）。照合は検索の鍵と同じ vim_find_match の 1
// 本で、 直前の検索とカーソルの変化は値で返し、状態は書かない。
#include "VimStepDetail.hpp"

#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExAddressKind.hpp"
#include "ExAddressSearch.hpp"
#include "ExAddressSearchKind.hpp"
#include "ExRangeWalk.hpp"
#include "LineNumber.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimCommandMotion.hpp"
#include "VimMatchRequest.hpp"
#include "VimSearch.hpp"
#include "VimSearchHit.hpp"
#include "VimSearchLanding.hpp"
#include "VimSearchOffset.hpp"
#include "VimSmartcase.hpp"
#include "VimSubstituteMemory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
// 歩く前の状態と view（どの検索も同じ 1 組を読む）。
using Walked = std::pair<const VimState &, const VimEditorView &>;

[[nodiscard]] VimSearchNotice notice_of(VimSearchNoticeKind kind, std::string pattern = {})
{
    return VimSearchNotice{kind, std::move(pattern), std::nullopt};
}

// 今の直前の検索（歩く途中の検索が先・無ければ歩く前の状態）。
[[nodiscard]] const std::optional<VimSearchSnapshot> &last_of(const VimState &state,
                                                              const VimExLocation &located) noexcept
{
    return located.search.has_value() ? located.search : state.last_search;
}

[[nodiscard]] VimSearchDirection direction_of(ExAddressSearchKind kind) noexcept
{
    switch (kind)
    {
    case ExAddressSearchKind::forward:
    case ExAddressSearchKind::last_forward:
    case ExAddressSearchKind::substitute:
        return VimSearchDirection::forward;
    case ExAddressSearchKind::backward:
    case ExAddressSearchKind::last_backward:
        return VimSearchDirection::backward;
    }
    std::unreachable();
}

// 打った検索の値（Vim の do_search）。直前の検索として覚え、打ったパターンは履歴に足す。空の
// パターンは直前の検索で、`:/` だけが前の行の足しも使い直す（`://` は足しを捨てる・実測）。
[[nodiscard]] std::expected<VimSearchSnapshot, VimSearchNotice>
typed_target(const VimState &state, const VimEditorView &view, const ExAddressSearch &search,
             VimExLocation &located)
{
    const VimSearchDirection direction = direction_of(search.kind);
    auto target =
        detail::typed_search(last_of(state, located), search.pattern, direction, view.search_case);
    if (!target.has_value())
    {
        return std::unexpected(notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    if (!search.pattern.empty())
    {
        located.searched.push_back(direction == VimSearchDirection::backward
                                       ? detail::ex_question_plain(search.pattern)
                                       : search.pattern);
    }
    if (search.closed || !search.pattern.empty())
    {
        target = target.value().with_line_offset(search.line_offset);
    }
    located.search = target;
    return std::move(target).value();
}

// `\/` `\?` の検索の値（最後の検索のパターン・Vim の RE_SEARCH）。覚えは変えない。
[[nodiscard]] std::expected<VimSearchSnapshot, VimSearchNotice>
last_target(const VimState &state, const VimExLocation &located)
{
    const auto &last = last_of(state, located);
    auto searched = last.has_value() ? last.value().searched() : std::nullopt;
    if (!searched.has_value())
    {
        return std::unexpected(notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    return std::move(searched).value();
}

// `\&` の検索の値（前の置換のパターン・Vim の RE_SUBST）。最後の検索のパターンになり、向きと行の
// 足しは前の検索のまま（`:?a?` の後の `:\&` の後の `n` は上へ・実測）。
[[nodiscard]] std::expected<VimSearchSnapshot, VimSearchNotice>
substitute_target(const VimState &state, const VimEditorView &view, VimExLocation &located)
{
    const auto pattern =
        state.last_substitute != nullptr ? state.last_substitute->pattern : std::nullopt;
    if (!pattern.has_value())
    {
        return std::unexpected(notice_of(VimSearchNoticeKind::no_previous_substitute));
    }
    const auto &last = last_of(state, located);
    const VimSearchDirection direction =
        last.has_value() ? last.value().direction() : VimSearchDirection::forward;
    VimSearchSnapshot target =
        VimSearchSnapshot::from(detail::ex_pattern_toward(pattern.value(), direction), direction,
                                view.search_case, VimSmartcase::honored)
            .with_offset(last.has_value() ? last.value().offset() : std::nullopt);
    located.search = target;
    return target;
}

[[nodiscard]] std::expected<VimSearchSnapshot, VimSearchNotice>
target_of(const VimState &state, const VimEditorView &view, const ExAddressSearch &search,
          VimExLocation &located)
{
    switch (search.kind)
    {
    case ExAddressSearchKind::forward:
    case ExAddressSearchKind::backward:
        return typed_target(state, view, search, located);
    case ExAddressSearchKind::last_forward:
    case ExAddressSearchKind::last_backward:
        return last_target(state, located);
    case ExAddressSearchKind::substitute:
        return substitute_target(state, view, located);
    }
    std::unreachable();
}

// 行 start の次（後ろ向きは手前）から探す問い。start が 1 より小さい（`:0;/pat/`）なら本文の頭の
// 前から: 前向きは 1 行目も当たり、後ろ向きは折り返すときだけ最後の行から探す（実測）。負の行からの
// 前向きは折り返すときだけ当たる。
[[nodiscard]] VimMatchRequest match_from(const VimEditorView &view, std::int64_t start,
                                         VimSearchDirection direction, bool wrapscan)
{
    const TextBuffer &text = view.text;
    const bool forward = direction == VimSearchDirection::forward;
    const bool before = start < 1;
    const LineNumber line{before ? (forward ? text.line_count() : 1)
                                 : static_cast<std::size_t>(start)};
    const Offset from = forward ? text.line_end(line) : text.line_start(line);
    return VimMatchRequest{text.position_of(from), direction, 1,
                           wrapscan || (forward && start == 0)};
}

// target のパターンの、行 start から direction への当たり。無ければ Vim の searchit の報せ。target
// の 足し（`/foo/e+2` の後の `:/`・#2469）は、行の頭から始める後ろ向きだけが起点を動かす（前向きは
// Vim が桁を MAXCOL に置くので動かさない・実測）。
[[nodiscard]] std::expected<VimSearchHit, VimSearchNotice> hit_from(const Walked &walked,
                                                                    const VimSearchSnapshot &target,
                                                                    std::int64_t start,
                                                                    VimSearchDirection direction)
{
    const auto &[state, view] = walked;
    const auto &pattern = target.parsed();
    if (!pattern)
    {
        return std::unexpected(VimSearchNotice{VimSearchNoticeKind::unsupported_pattern,
                                               std::string{}, pattern.error()});
    }
    VimMatchRequest request = match_from(view, start, direction, state.wrapscan);
    const VimMatchRequest shifted = vim_offset_request(view.text, request, target.offset());
    request.edge = shifted.edge;
    const auto hit =
        vim_find_match(view.text, pattern.value(),
                       direction == VimSearchDirection::backward && start >= 1 ? shifted : request);
    if (hit)
    {
        return hit.value();
    }
    // `:0;/pat/` は nowrapscan でも折り返す問いで探すので、報せは設定から決め直す。
    const bool bottom = !state.wrapscan && direction == VimSearchDirection::forward;
    return std::unexpected(
        notice_of(bottom ? VimSearchNoticeKind::hit_bottom_without_match : hit.error(),
                  std::string(target.text())));
}

// 本文の端で折り返した報せ。本文の頭の前から（start が 1 より小さい）は折り返しに数えない。
[[nodiscard]] std::optional<VimSearchNotice>
wrapped_notice(const VimSearchHit &hit, std::int64_t start, VimSearchDirection direction)
{
    if (!hit.wrapped || start < 1)
    {
        return std::nullopt;
    }
    return notice_of(direction == VimSearchDirection::forward
                         ? VimSearchNoticeKind::wrapped_to_top
                         : VimSearchNoticeKind::wrapped_to_bottom);
}

// 検索 1 つの行（番地の足しの前）。start は探し始める行。
[[nodiscard]] std::expected<std::int64_t, VimSearchNotice>
searched_line(const Walked &walked, const ExAddressSearch &search, std::int64_t start,
              VimExLocation &located)
{
    const auto &[state, view] = walked;
    const auto found = target_of(state, view, search, located);
    if (!found)
    {
        return std::unexpected(found.error());
    }
    const VimSearchDirection direction = direction_of(search.kind);
    // 足しを当てるのは打った検索だけ（`\/` は Vim の searchit を直に呼ぶ・実測）。
    const bool typed =
        search.kind == ExAddressSearchKind::forward || search.kind == ExAddressSearchKind::backward;
    const VimSearchSnapshot target =
        typed ? found.value() : found.value().with_offset(std::nullopt);
    const auto hit = hit_from(walked, target, start, direction);
    if (!hit)
    {
        return std::unexpected(hit.error());
    }
    located.wrapped = wrapped_notice(hit.value(), start, direction);
    const Offset landed =
        vim_offset_landed(view.text, view.text.offset_of(hit.value().position), target.offset());
    return static_cast<std::int64_t>(view.text.position_of(landed).line.value);
}

// 行に足しを足した値。`;` で重ねた大きな足しがあふれないよう、どちらも本文より十分に大きい値で
// 止める（本文の外の行はどれも同じ答えになる）。
[[nodiscard]] std::int64_t moved_line(std::int64_t line, std::int64_t offset) noexcept
{
    constexpr std::int64_t limit = std::int64_t{1} << 61;
    return std::clamp(line, -limit, limit) + std::clamp(offset, -limit, limit);
}

// 番地 1 つの行（本文の外と負の値も返す）。cursor はカーソルの行（`:0;` `:-9;` の後ろは 1
// より小さい）。 検索は、前に解いた行が 1 以上ならその行から、ほかはカーソルから探す（Vim の
// get_address）。
[[nodiscard]] std::expected<std::int64_t, VimSearchNotice> address_line(const Walked &walked,
                                                                        const ExAddress &address,
                                                                        std::int64_t cursor,
                                                                        VimExLocation &located)
{
    const VimEditorView &view = walked.second;
    std::int64_t line = cursor;
    if (address.base != ExAddressBase::current && address.base != ExAddressBase::omitted)
    {
        const auto base = detail::ex_address_base(view, address, 1);
        if (!base)
        {
            return std::unexpected(notice_of(base.error()));
        }
        line = base.value();
    }
    line = moved_line(line, address.offset);
    const auto last = static_cast<std::int64_t>(view.text.line_count());
    for (const ExAddressSearch &search : address.searches)
    {
        const auto found =
            searched_line(walked, search, line > 0 ? std::min(line, last) : cursor, located);
        if (!found)
        {
            return found;
        }
        line = moved_line(found.value(), search.offset);
    }
    return line;
}

// 種類 kind の命令が番地 address を読めるか（Vim の get_address の addr_type の断り・#2343）。
[[nodiscard]] bool readable(ExAddressKind kind, const ExAddress &address) noexcept
{
    const bool numbered = address.base == ExAddressBase::number;
    const bool omitted = address.base == ExAddressBase::omitted;
    const bool names_line = address.base == ExAddressBase::mark || !address.searches.empty();
    switch (kind)
    {
    case ExAddressKind::lines:
        return true;
    case ExAddressKind::numbers:
    case ExAddressKind::buffers:
        return !names_line;
    case ExAddressKind::places:
        return !names_line && address.base != ExAddressBase::whole_last;
    case ExAddressKind::none:
        return !names_line && (numbered || omitted || address.base == ExAddressBase::whole_last);
    case ExAddressKind::relative_places:
        return !names_line && (numbered || (omitted && address.offset == 0));
    }
    std::unreachable();
}

// 読める番地を、種類 kind の数え方で解く番地に写す。行と数の種類は本文の行のまま数え、ほかは
// 番号でない基点を番号に替える。engine はタブ・窓・バッファの数を知らないので、1 つだけの Vim と
// 同じ 1 番目に数える（限界・ADR 0168 の追補）。
[[nodiscard]] ExAddress counted_address(ExAddressKind kind, const ExAddress &address)
{
    if (address.base == ExAddressBase::number)
    {
        return address;
    }
    const auto counted = [&address](std::size_t base, std::int64_t offset)
    { return ExAddress{ExAddressBase::number, base, '\0', offset, address.after_semicolon, {}}; };
    switch (kind)
    {
    case ExAddressKind::lines:
    case ExAddressKind::numbers:
        return address;
    case ExAddressKind::none:
        return counted(0, address.offset);
    case ExAddressKind::places:
    case ExAddressKind::relative_places:
        return counted(1, address.offset);
    case ExAddressKind::buffers:
        return counted(1, 0);
    }
    std::unreachable();
}
} // namespace

namespace detail
{
VimExLocation ex_range_located(const VimState &state, const VimEditorView &view,
                               const ExRangeWalk &walk)
{
    VimExLocation located{};
    const auto last = static_cast<std::int64_t>(view.text.line_count());
    auto cursor = static_cast<std::int64_t>(view.text.position_of(view.selection.caret).line.value);
    std::int64_t line = cursor;
    for (const ExAddress &address : walk.range.addresses)
    {
        if (address.after_semicolon)
        {
            // Vim は `;` でカーソルをその行へ置き、行が 0 より大きいときだけ本文の中へ寄せる。
            cursor = std::min(line, last);
            // 桁は `;` ごとに寄せるので、途中の短い行で縮んだ桁は戻らない（実測）。
            located.cursor = ex_kept_column(
                view.text, static_cast<std::size_t>(std::max<std::int64_t>(cursor, 1)),
                ex_location_caret(view, located));
        }
        if (!readable(walk.kind, address))
        {
            located.failure =
                notice_of(walk.kind == ExAddressKind::none ? VimSearchNoticeKind::no_range_allowed
                                                           : VimSearchNoticeKind::invalid_range);
            return located;
        }
        const auto found =
            address_line(Walked{state, view}, counted_address(walk.kind, address), cursor, located);
        if (!found)
        {
            located.failure = found.error();
            return located;
        }
        line = found.value();
        located.range.addresses.push_back(
            ExAddress{ExAddressBase::number, 0, '\0', line, false, {}});
    }
    return located;
}

VimState ex_location_remembered(const VimState &state, const VimExLocation &located)
{
    return located.search.has_value() ? search_remembered(state, located.search.value()) : state;
}

Offset ex_location_caret(const VimEditorView &view, const VimExLocation &located)
{
    return located.cursor.value_or(view.selection.caret);
}

VimStep ex_location_noted(VimStep step, const VimEditorView &view, const VimExLocation &located)
{
    // `;` のカーソルは命令の前のカーソル（u の戻り先と、動かない命令の後のカーソル）。
    if (located.cursor.has_value() && !step.restore.has_value())
    {
        step.restore = ex_location_caret(view, located);
    }
    if (!step.notice.has_value())
    {
        step.notice = located.wrapped;
    }
    // 命令の行き先の検索（`:/a/m/b/`）は範囲の検索の後。
    step.searched.insert(step.searched.begin(), located.searched.begin(), located.searched.end());
    return step;
}

// 検索か `;` を含む番地へのオペレータ（`d:/pat/`・#2084）。範囲を歩いて行の番地に替え、同じ道へ
// 流す。オペレータの始まりは歩く前のキャレットのまま（Vim の oap->start）で、`;` が動かした
// カーソルが残るのは断ったときだけ。
VimStep ex_located_operation(const VimState &state, const VimEditorView &view,
                             const VimCommandMotion &motion, const ExRange &range)
{
    VimExLocation located = ex_range_located(state, view, ExRangeWalk{range, ExAddressKind::lines});
    const VimState next = ex_location_remembered(state, located);
    VimCommandMotion placed = motion;
    placed.line = ExLineRequest{located.range};
    VimStep step = located.failure.has_value()
                       ? ex_noticed(vim_operator_cleared(next), located.failure.value(),
                                    VimRepeatFailure::refused)
                       : vim_command_operated(next, view, placed);
    if (!step.failure.has_value())
    {
        located.cursor.reset();
    }
    return ex_location_noted(std::move(step), view, located);
}

// キャレットのバイトの桁を別の行に置いた位置（Vim は桁を保ち check_cursor_col が行の最後の文字と
// 文字の頭へ寄せる）。
[[nodiscard]] Offset ex_kept_column(const TextBuffer &text, std::size_t line, Offset caret)
{
    const std::size_t wanted = caret.value - text.line_start(text.line_containing(caret)).value;
    const std::string body = text.line_text(LineNumber{line});
    std::size_t at = 0;
    while (at < body.size())
    {
        const std::size_t next = vim_character_end(body, Offset{at}).value;
        if (next > wanted || next >= body.size())
        {
            break;
        }
        at = next;
    }
    return Offset{text.line_start(LineNumber{line}).value + at};
}
} // namespace detail

VimStep vim_range_walked(const VimState &state, const VimEditorView &view, const ExRangeWalk &walk)
{
    VimStep step = detail::ex_located_step(
        state, view, walk,
        [](const VimState &next, const VimEditorView & /*moved*/, const ExRange & /*lines*/)
        { return VimStep{detail::ex_rested(next), VimNoEffect{}}; });
    // 断られた行は欲しい列を変えない（`4G$:2;+1foo` の後の `j` も行末へ・実測）。
    step.next.wanted_column = detail::wanted_column_of(view.text, state, view.selection.caret);
    return step;
}
} // namespace nenenib::core
