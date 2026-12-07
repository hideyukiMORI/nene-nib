// 読み直しの 1 区間（#2166・ADR 0202 の決定 5）の性質。でたらめな 2 つの本文（ASCII・2〜4 バイトの
// UTF-8・LF・CRLF・lone CR の混ざり）と、今の本文の上のキャレット（コードポイントの頭）について:
//   1. 今の本文の range を text に置き換えると、読み直した本文になる。
//   2. range の両端と、置き換えた後の text の両端は、コードポイントの境目で、CRLF を割らない。
//   3. 置き換えた後のキャレットは読み直した本文の中のコードポイントの頭。区間より前のキャレットは
//      動かず、区間より後ろのキャレットは長さの差だけずれる。
//   4. 2 つの本文が同じなら range も text も空で、キャレットは動かない。
// 生成器は std::mt19937_64 の剰余だけを使い、分布の型は使わない。時計と環境変数は読まない。
#include "Offset.hpp"
#include "ReloadSpan.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using Random = std::mt19937_64;

constexpr std::uint64_t reload_seed = 0x2166'0202U;
constexpr std::size_t reload_rounds = 4000;

// 本文の部品。共通の頭と尻が長く残るように、短い本文を書き換えて 2 つ目を作る。
constexpr std::array<std::string_view, 10> pieces{
    "a", "b", "\n", "\r\n", "\r", "\xC3\xA9", "\xE3\x81\x82", "\xE3\x81\x84", "\xF0\x9F\x98\x80",
    "xy"};

[[nodiscard]] std::size_t below(Random &random, std::size_t bound)
{
    return static_cast<std::size_t>(random() % bound);
}

[[nodiscard]] std::vector<std::string_view> random_pieces(Random &random)
{
    std::vector<std::string_view> made;
    const std::size_t count = below(random, 12);
    for (std::size_t index = 0; index < count; ++index)
    {
        made.push_back(pieces.at(below(random, pieces.size())));
    }
    return made;
}

// 部品の列を 1 か所だけ書き換える（消す・足す・替える）。
[[nodiscard]] std::vector<std::string_view> mutated(Random &random,
                                                    std::vector<std::string_view> made)
{
    const std::size_t at = below(random, made.size() + 1);
    const std::size_t kind = below(random, 3);
    const auto piece = pieces.at(below(random, pieces.size()));
    if (kind == 1 || at == made.size())
    {
        made.insert(made.begin() + static_cast<std::ptrdiff_t>(at), piece);
    }
    else if (kind == 0)
    {
        made.erase(made.begin() + static_cast<std::ptrdiff_t>(at));
    }
    else
    {
        made.at(at) = piece;
    }
    return made;
}

[[nodiscard]] std::string joined_pieces(const std::vector<std::string_view> &made)
{
    std::string text;
    for (const auto piece : made)
    {
        text.append(piece);
    }
    return text;
}

[[nodiscard]] bool continuation(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

// at がコードポイントの頭（か終わり）で、CR と LF の間でない。
[[nodiscard]] bool clean_cut(std::string_view text, std::size_t at) noexcept
{
    if (at > text.size())
    {
        return false;
    }
    if (at < text.size() && continuation(text[at]))
    {
        return false;
    }
    return at == 0 || at == text.size() || text[at - 1] != '\r' || text[at] != '\n';
}

[[nodiscard]] bool code_point_start(std::string_view text, std::size_t at) noexcept
{
    return at <= text.size() && (at == text.size() || !continuation(text[at]));
}

// 今の本文の上のコードポイントの頭をでたらめに選ぶ。
[[nodiscard]] std::size_t random_caret(Random &random, std::string_view text)
{
    std::size_t at = below(random, text.size() + 1);
    while (at > 0 && at < text.size() && continuation(text[at]))
    {
        --at;
    }
    return at;
}

void check_round(std::string_view before, std::string_view after, std::size_t caret,
                 std::size_t &broken)
{
    const auto span = core::reload_span(before, after, core::Offset{caret});
    const std::size_t begin = span.range.begin.value;
    const std::size_t end = span.range.end.value;
    std::string replaced(before.substr(0, begin));
    replaced += span.text;
    replaced += before.substr(end);
    const std::size_t text_end = begin + span.text.size();
    const std::size_t moved = span.caret.value;
    const bool placed = caret <= begin ? moved == caret
                        : caret >= end ? moved + end == caret + text_end
                                       : begin <= moved && moved <= text_end;
    const bool cut = clean_cut(before, begin) && clean_cut(before, end) &&
                     clean_cut(after, begin) && clean_cut(after, text_end);
    const bool same = before != after || (begin == end && span.text.empty() && moved == caret);
    const bool ok = begin <= end && end <= before.size() && replaced == after && cut &&
                    code_point_start(after, moved) && placed && same;
    if (!ok)
    {
        ++broken;
    }
}
} // namespace

void verify_reload_span_property_scope()
{
    Random random{reload_seed};
    std::size_t broken = 0;
    for (std::size_t round = 0; round < reload_rounds; ++round)
    {
        const auto made = random_pieces(random);
        const std::string before = joined_pieces(made);
        const std::string after = round % 7 == 0 ? before : joined_pieces(mutated(random, made));
        check_round(before, after, random_caret(random, before), broken);
    }
    expect(broken == 0, "every reload span rebuilds the file at clean cuts and moves the caret "
                        "only by the length difference past the span");
    // 名指しの例: 真ん中の 1 文字だけが替わる・CRLF の LF の後ろに足す・同じ本文。
    const auto middle = core::reload_span("abc\r\ndef", "abc\r\nxef", core::Offset{8});
    expect(middle.range.begin.value == 5 && middle.range.end.value == 6 && middle.text == "x" &&
               middle.caret.value == 8,
           "one changed letter is one small span and a caret behind it stays in place");
    const auto crlf = core::reload_span("a\r\nb", "a\r\r\nb", core::Offset{0});
    expect(clean_cut("a\r\nb", crlf.range.begin.value) && clean_cut("a\r\nb", crlf.range.end.value),
           "a span never cuts between CR and LF");
    const auto same = core::reload_span("あい", "あい", core::Offset{3});
    expect(same.range.begin.value == same.range.end.value && same.text.empty() &&
               same.caret.value == 3,
           "the same text gives an empty span and keeps the caret");
}
} // namespace nenenib::tests
