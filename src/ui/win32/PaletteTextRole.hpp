#pragma once

#include <cstdint>

namespace nenenib::ui::win32
{
// Ctrl+P の面の行の欄の文字組みが layout に焼く違い（#900）。同じ文字列・書式・寸法でも
// 焼き方が違えば別の資源にする。plain は名前と鍵、trimmed は場所（文字単位の省略記号）、
// trailing は右端の補足（右寄せ）。marked は補完の面の当たった字を太字にした名前（鍵の文字列に
// 範囲を畳む）、wrapped は補完の説明の欄の折り返す文（上に寄せる・#2337）。
enum class PaletteTextRole : std::uint8_t
{
    plain,
    trimmed,
    trailing,
    marked,
    wrapped,
};
} // namespace nenenib::ui::win32
