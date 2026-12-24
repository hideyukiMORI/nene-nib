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
// 輪の 1 周で動く物。search は今の直前の検索、place は今までの答え、direction はこの検索の向き。
struct Walk
{
    std::optional<VimSearchSnapshot> search;
    VimTypedPlace place;
    VimSearchDirection direction;
};

[[nodiscard]] VimSearchNotice notice_of(VimSearchNoticeKind kind, std::string_view pattern = {})
{
    return VimSearchNotice{kind, std::string{pattern}, std::nullopt};
}

// この検索の値（向きは first）。Vim は向きを 1 つ目の検索の鍵からだけ覚える（`/foo/;?bar?` の後の
// `n` は前へ探す・実測）。閉じる区切りか字があれば足しを置き直し、`/` だけは前の足しを使う。
[[nodiscard]] std::optional<VimSearchSnapshot>
linked_search(const std::optional<VimSearchSnapshot> &last, const VimSearchCommand &command,
              VimSearchDirection direction, const VimTypedRequest &request)
{
    auto search = detail::typed_search(last, command.pattern, direction, request.letter_case);
    if (!search.has_value())
    {
        return std::nullopt;
    }
    if (command.closed || !command.pattern.empty())
    {
        search = search.value().with_offset(command.offset);
    }
    return direction == request.direction
               ? std::move(search)
               : std::optional{
                     detail::turned_search(search.value(), request.direction, request.letter_case)};
}

[[nodiscard]] bool lands_on_end(const std::optional<VimSearchOffset> &offset) noexcept
{
    return offset.has_value() && offset.value().kind == VimSearchOffsetKind::end;
}

// 検索 1 つを今の位置から流す。
[[nodiscard]] std::expected<void, VimSearchNotice> linked(const TextBuffer &text, Walk &walk,
                                                          const VimSearchCommand &command,
                                                          const VimTypedRequest &request)
{
    const VimSearchDirection direction = walk.direction;
    auto search = linked_search(walk.search, command, direction, request);
    if (!search.has_value())
    {
        return std::unexpected(notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    walk.search = std::move(search);
    const VimSearchSnapshot &now = walk.search.value();
    if (!now.parsed())
    {
        return std::unexpected(VimSearchNotice{VimSearchNoticeKind::unsupported_pattern,
                                               std::string{}, now.parsed().error()});
    }
    const auto found = vim_find_landing(text, now.parsed().value(),
                                        VimMatchRequest{text.position_of(walk.place.at), direction,
                                                        request.count, request.wrapscan},
                                        now.offset());
    if (!found)
    {
        return std::unexpected(notice_of(found.error(), now.text()));
    }
    walk.place.at = found.value().at;
    walk.place.hit = found.value().hit;
    walk.place.inclusive = walk.place.inclusive || lands_on_end(now.offset());
    if (found.value().wrapped)
    {
        walk.place.wrapped = notice_of(direction == VimSearchDirection::forward
                                           ? VimSearchNoticeKind::wrapped_to_top
                                           : VimSearchNoticeKind::wrapped_to_bottom);
    }
    return {};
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

VimTypedLanding vim_typed_landing(const TextBuffer &text,
                                  const std::optional<VimSearchSnapshot> &last,
                                  const VimTypedRequest &request)
{
    Walk walk{last, VimTypedPlace{request.from, request.from, false, std::nullopt},
              request.direction};
    std::string_view rest = request.text;
    while (true)
    {
        const VimSearchCommand command = vim_search_command(rest, walk.direction);
        const auto one = linked(text, walk, command, request);
        if (!one)
        {
            return VimTypedLanding{std::move(walk.search), std::unexpected(one.error())};
        }
        if (!command.next.has_value())
        {
            return VimTypedLanding{std::move(walk.search), std::move(walk.place)};
        }
        const auto next = vim_chained_direction(command.next.value());
        if (!next.has_value())
        {
            return VimTypedLanding{
                std::move(walk.search),
                std::unexpected(notice_of(VimSearchNoticeKind::expected_chained_search))};
        }
        walk.direction = next.value();
        rest = command.next.value().substr(1);
    }
}

std::optional<Offset> vim_typed_match(const TextBuffer &text,
                                      const std::optional<VimSearchSnapshot> &last,
                                      const VimTypedRequest &request)
{
    const VimTypedLanding typed = vim_typed_landing(text, last, request);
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
