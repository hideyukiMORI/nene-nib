#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace nenenib::core
{
// 「解読」の家族が分け合う部品（ADR 0203 の §9 の段 3・ADR 0189 の決定 6）。探して見る面の待ちの
// 演出（finder_noise・P3・未実装）と、起動画面の遊びの演出
// C「ほどけて組み直る」が同じ表と同じ閾値を 読む。先に入った C
// がここに置き、後の側は同じ物を読む（ARC-001）。時計・乱数に触れない。

// 乱れた字の表（採用案 docs/design/2026-11-16-finder-look.md の「乱れた文字」の並び）。半角カタカナ
// ｱ〜ﾉ（U+FF71〜U+FF89）・数字・記号。どれも 1 升の幅。CNF-016 の字句の検査に掛からないよう UTF-8
// の バイトで書く。
inline constexpr std::array<std::string_view, 44> decode_noise_glyphs{"\xEF\xBD\xB1",
                                                                      "\xEF\xBD\xB2",
                                                                      "\xEF\xBD\xB3",
                                                                      "\xEF\xBD\xB4",
                                                                      "\xEF\xBD\xB5",
                                                                      "\xEF\xBD\xB6",
                                                                      "\xEF\xBD\xB7",
                                                                      "\xEF\xBD\xB8",
                                                                      "\xEF\xBD\xB9",
                                                                      "\xEF\xBD\xBA",
                                                                      "\xEF\xBD\xBB",
                                                                      "\xEF\xBD\xBC",
                                                                      "\xEF\xBD\xBD",
                                                                      "\xEF\xBD\xBE",
                                                                      "\xEF\xBD\xBF",
                                                                      "\xEF\xBE\x80",
                                                                      "\xEF\xBE\x81",
                                                                      "\xEF\xBE\x82",
                                                                      "\xEF\xBE\x83",
                                                                      "\xEF\xBE\x84",
                                                                      "\xEF\xBE\x85",
                                                                      "\xEF\xBE\x86",
                                                                      "\xEF\xBE\x87",
                                                                      "\xEF\xBE\x88",
                                                                      "\xEF\xBE\x89",
                                                                      "0",
                                                                      "1",
                                                                      "2",
                                                                      "3",
                                                                      "4",
                                                                      "5",
                                                                      "6",
                                                                      "7",
                                                                      "8",
                                                                      "9",
                                                                      "#",
                                                                      "$",
                                                                      "%",
                                                                      "&",
                                                                      "=",
                                                                      "+",
                                                                      "<",
                                                                      ">",
                                                                      "/"};

// 乱れた字の 1 つ（pick は呼び手が mixed32 で引いた値）。
[[nodiscard]] constexpr std::string_view decode_noise_glyph(std::uint32_t pick) noexcept
{
    return decode_noise_glyphs.at(pick % decode_noise_glyphs.size());
}

// 左から戻る順の閾値: 横の位置 position（0〜extent）の字が戻り始めるまでの遅れ（frame）。spread を
// extent に比例して配る（左の端は 0・右の端は spread）。extent が 0 以下なら
// 0、範囲の外は端に寄せる。
[[nodiscard]] constexpr std::uint32_t
decode_reveal_delay(std::int64_t position, std::int64_t extent, std::uint32_t spread) noexcept
{
    if (extent <= 0 || position <= 0)
    {
        return 0;
    }
    const std::int64_t clamped = position < extent ? position : extent;
    return static_cast<std::uint32_t>((clamped * std::int64_t{spread}) / extent);
}
} // namespace nenenib::core
