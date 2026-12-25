// scope `--vim-search`
// の続き（#2469・#1334）。巨大な回数の検索は、前に着いた位置へ戻ったら残りの回数から
// 繰り返しの分を飛ばす。着く所は 1
// 歩ずつ歩いた答えと同じで、歩く数は回数に依らない。時計は読まない。
#include "Offset.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimMatchCycle.hpp"
#include "VimMatchEdge.hpp"
#include "VimMatchRequest.hpp"
#include "VimPattern.hpp"
#include "VimPatternCase.hpp"
#include "VimSearch.hpp"
#include "VimSearchDirection.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
using nenenib::core::Offset;
using nenenib::core::TextBuffer;
using nenenib::core::VimMatchRequest;

constexpr std::size_t places = 5;
// 次の位置の表（位置 n の次は表の n 番目）。
using Steps = std::array<std::size_t, places>;

// count 歩を 1 歩ずつ。
[[nodiscard]] std::size_t plain_end(const Steps &next, std::size_t count)
{
    std::size_t at = 0;
    for (std::size_t step = 0; step < count; ++step)
    {
        at = next.at(at);
    }
    return at;
}

// vim_find_match と同じ輪。着いた所と、歩いた数。
[[nodiscard]] std::pair<std::size_t, std::size_t> skipped_end(const Steps &next, std::size_t count)
{
    std::optional<core::VimMatchCycle> cycle;
    std::size_t at = 0;
    std::size_t walked = 0;
    for (std::size_t step = 0; step < count; ++step)
    {
        at = next.at(at);
        ++walked;
        step = core::vim_cycled_step(cycle, Offset{at}, step, count);
    }
    return {at, walked};
}

// 5 か所の次の位置の表は 5^5 通り。どの助走と輪の形でも、小さい回数の全部で同じ所に着く。
void verify_every_shape()
{
    constexpr std::size_t shapes = 3125;
    constexpr std::size_t counts = 24;
    // 5 と、5 以下の輪の長さの公倍数 60 を足した回数は、助走の後の同じ所。
    constexpr std::size_t huge = 999'999'960;
    bool same = true;
    std::size_t most = 0;
    for (std::size_t shape = 0; shape < shapes; ++shape)
    {
        Steps next{};
        std::size_t rest = shape;
        for (std::size_t &to : next)
        {
            to = rest % places;
            rest /= places;
        }
        for (std::size_t count = 1; count <= counts; ++count)
        {
            same = same && skipped_end(next, count).first == plain_end(next, count);
        }
        const auto [at, walked] = skipped_end(next, huge);
        same = same && at == plain_end(next, 60);
        most = walked > most ? walked : most;
    }
    expect(same, "skipping the repeats lands where walking every step does");
    expect(most <= places * 4U, "the steps walked do not grow with the count");
}

// 本物の検索でも、小さい回数の全部で 1 回ずつの検索と同じ所に着く（後ろ向きの 1
// 回は起点の位置だけで 決まる）。巨大な回数は、同じ剰余の小さい回数と同じ所。
void verify_real_searches()
{
    constexpr std::array<std::string_view, 6> patterns{"o*", "\\w*", "$", "\\<", "b\\|$", "o"};
    const auto read = TextBuffer::from_utf8("oob oob\naa\n\nb");
    expect(read.has_value(), "the body is valid");
    if (!read.has_value())
    {
        return;
    }
    const TextBuffer &text = read.value();
    // 本文の位置は 14 か所なので、助走は 14 歩まで。14 以下の輪の長さの公倍数。
    constexpr std::size_t period = 360'360;
    for (const std::string_view typed : patterns)
    {
        const auto pattern = core::VimPattern::parse(typed, core::VimSearchDirection::backward,
                                                     core::VimPatternCase::sensitive);
        expect(pattern.has_value(), "the pattern is valid");
        if (!pattern.has_value())
        {
            continue;
        }
        const auto found = [&text, &pattern](core::TextPosition from, std::size_t count)
        {
            const auto hit =
                core::vim_find_match(text, pattern.value(),
                                     VimMatchRequest{from, core::VimSearchDirection::backward,
                                                     count, true, core::VimMatchEdge::end});
            return hit.has_value() ? hit.value().position : core::TextPosition{};
        };
        const core::TextPosition start = text.position_of(Offset{text.size_bytes()});
        core::TextPosition at = start;
        for (std::size_t count = 1; count <= 40; ++count)
        {
            at = found(at, 1);
            expect(found(start, count) == at, "a count lands where single searches do");
            expect(count < 14 || found(start, count + period * 2'000U) == at,
                   "and so does a huge count of the same remainder");
        }
    }
}
} // namespace

void verify_vim_match_cycle()
{
    verify_every_shape();
    verify_real_searches();
}
} // namespace nenenib::tests
