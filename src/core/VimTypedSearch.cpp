// 検索の行（`/foo/e;?bar?`）を区切り・足し・連なりごと流す（#2469・Vim の do_search の for の輪）。
#include "VimTypedSearch.hpp"

#include "VimCaret.hpp"
#include "VimMatchRequest.hpp"
#include "VimSearch.hpp"
#include "VimSearchCommand.hpp"
#include "VimSearchLanding.hpp"
#include "VimStepDetail.hpp"

#include <expected>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
[[nodiscard]] VimSearchNotice notice_of(VimSearchNoticeKind kind, std::string_view pattern = {})
{
    return VimSearchNotice{kind, std::string{pattern}, std::nullopt};
}

// この検索の値。閉じる区切りか字があれば足しを置き直し、`/` だけは前の足しを使う。
[[nodiscard]] std::optional<VimSearchSnapshot>
linked_search(const std::optional<VimSearchSnapshot> &last, const VimSearchCommand &command,
              const VimTypedRequest &request)
{
    auto search =
        detail::typed_search(last, command.pattern, request.direction, request.letter_case);
    return search.has_value() && (command.closed || !command.pattern.empty())
               ? std::optional{search.value().with_offset(command.offset)}
               : search;
}

[[nodiscard]] bool lands_on_end(const std::optional<VimSearchOffset> &offset) noexcept
{
    return offset.has_value() && offset.value().kind == VimSearchOffsetKind::end;
}

// 検索 1 つを request の位置から流す。search は今の直前の検索で、見つからなくても置き直す。答えの
// at にはまだ足しを当てない。
[[nodiscard]] std::expected<VimTypedPlace, VimSearchNotice>
linked(const TextBuffer &text, std::optional<VimSearchSnapshot> &search,
       const VimSearchCommand &command, const VimTypedRequest &request)
{
    auto next = linked_search(search, command, request);
    if (!next.has_value())
    {
        return std::unexpected(notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    search = next;
    const VimSearchSnapshot &now = next.value();
    if (!now.parsed())
    {
        return std::unexpected(VimSearchNotice{VimSearchNoticeKind::unsupported_pattern,
                                               std::string{}, now.parsed().error()});
    }
    const VimMatchRequest asked{text.position_of(request.from),
                                request.direction,
                                request.count,
                                request.wrapscan,
                                VimMatchEdge::begin,
                                request.origin};
    const auto found =
        vim_find_match(text, now.parsed().value(), vim_offset_request(text, asked, now.offset()));
    if (!found)
    {
        return std::unexpected(notice_of(found.error(), now.text()));
    }
    const auto wrapped = request.direction == VimSearchDirection::forward
                             ? VimSearchNoticeKind::wrapped_to_top
                             : VimSearchNoticeKind::wrapped_to_bottom;
    const Offset hit = text.offset_of(found.value().position);
    return VimTypedPlace{hit, hit, lands_on_end(now.offset()),
                         found.value().wrapped ? std::optional{notice_of(wrapped)} : std::nullopt};
}

// 当たりの端 hit に、search の足しを当てた位置。
[[nodiscard]] Offset landed(const TextBuffer &text, const std::optional<VimSearchSnapshot> &search,
                            Offset hit)
{
    return search.has_value() ? vim_offset_landed(text, hit, search.value().offset()) : hit;
}

// 手前の検索から引き継ぐ物を足した答え。終わりの字を含むか（`e`）は 1
// 度立つと残り、折り返しの報せは 新しい方が勝つ。
[[nodiscard]] VimTypedPlace carried(VimTypedPlace place, const VimTypedPlace &before)
{
    place.inclusive = place.inclusive || before.inclusive;
    if (!place.wrapped.has_value())
    {
        place.wrapped = before.wrapped;
    }
    return place;
}

// 連なりを端から流す。最後の検索の足しは当てない（打っている間は当たりだけを見せるので、1
// 打鍵ごとに 足しの分を歩かない）。
[[nodiscard]] VimTypedLanding chained(const TextBuffer &text,
                                      const std::optional<VimSearchSnapshot> &last,
                                      VimTypedRequest request)
{
    std::optional<VimSearchSnapshot> search = last;
    VimTypedPlace place{request.from, request.from, false, std::nullopt};
    while (true)
    {
        const VimSearchCommand command = vim_search_command(request.text, request.direction);
        auto one = linked(text, search, command, request);
        if (!one)
        {
            return VimTypedLanding{std::move(search), std::unexpected(one.error())};
        }
        place = carried(std::move(one).value(), place);
        if (!command.next.has_value())
        {
            return VimTypedLanding{std::move(search), std::move(place)};
        }
        const auto next = vim_chained_direction(command.next.value());
        if (!next.has_value())
        {
            return VimTypedLanding{
                std::move(search),
                std::unexpected(notice_of(VimSearchNoticeKind::expected_chained_search))};
        }
        request.from = landed(text, search, place.hit);
        request.origin = VimMatchOrigin::inside;
        request.direction = next.value();
        request.text = command.next.value().substr(1);
    }
}

// 連なりの 1 つを読んだ後に見せるパターン。shown
// は手前まで（空のパターンはそれを使い、最初なら直前の 検索。写すのは `//`
// の形のときだけなので、打鍵の道の費用は増えない）。
[[nodiscard]] std::optional<VimPattern>
shown_by(std::optional<VimPattern> shown, const std::optional<VimSearchSnapshot> &last,
         std::expected<VimPattern, VimPatternFailure> parsed, bool empty)
{
    if (!empty)
    {
        return parsed ? std::optional{std::move(parsed).value()} : std::nullopt;
    }
    if (shown.has_value() || !last.has_value() || !last.value().parsed())
    {
        return shown;
    }
    return last.value().parsed().value();
}
} // namespace

std::optional<VimSearchDirection> vim_chained_direction(std::string_view text) noexcept
{
    if (text.starts_with('/'))
    {
        return VimSearchDirection::forward;
    }
    return text.starts_with('?') ? std::optional{VimSearchDirection::backward} : std::nullopt;
}

// Vim は向きを 1 つ目の検索の鍵からだけ覚える（`/foo/;?bar?` の後の `n` は前へ探す・実測）。
VimTypedLanding vim_typed_landing(const TextBuffer &text,
                                  const std::optional<VimSearchSnapshot> &last,
                                  const VimTypedRequest &request)
{
    VimTypedLanding typed = chained(text, last, request);
    if (typed.place.has_value())
    {
        typed.place.value().at = landed(text, typed.search, typed.place.value().hit);
    }
    if (typed.search.has_value() && typed.search.value().direction() != request.direction)
    {
        typed.search =
            detail::turned_search(typed.search.value(), request.direction, request.letter_case);
    }
    return typed;
}

std::optional<Offset> vim_typed_match(const TextBuffer &text,
                                      const std::optional<VimSearchSnapshot> &last,
                                      const VimTypedRequest &request)
{
    const VimTypedLanding typed = chained(text, last, request);
    if (!typed.place.has_value() || !typed.search.has_value())
    {
        return std::nullopt;
    }
    const Offset hit = typed.place.value().hit;
    const VimSearchSnapshot &search = typed.search.value();
    if (!lands_on_end(search.offset()) || !search.parsed())
    {
        return hit;
    }
    // hit は当たりの最後の文字なので、そこで終わる当たりの始まりへ戻す。
    const Offset end = vim_character_after(text, hit, text.line_end(text.position_of(hit).line));
    const auto match = vim_last_match_ending_by(text, search.parsed().value(), end);
    return match.has_value() ? match.value().begin : hit;
}

std::optional<VimPattern> vim_typed_pattern(const std::optional<VimSearchSnapshot> &last,
                                            std::string_view text, VimSearchDirection direction,
                                            VimPatternCase letter_case)
{
    std::optional<VimPattern> shown;
    while (true)
    {
        const VimSearchCommand command = vim_search_command(text, direction);
        shown = shown_by(std::move(shown), last,
                         vim_search_pattern(command.pattern, direction, letter_case),
                         command.pattern.empty());
        if (!shown.has_value() || !command.next.has_value())
        {
            return shown;
        }
        const auto next = vim_chained_direction(command.next.value());
        if (!next.has_value())
        {
            return std::nullopt;
        }
        direction = next.value();
        text = command.next.value().substr(1);
    }
}
} // namespace nenenib::core
