#pragma once

#include "FontFamilies.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 字体を変える Ex の命令の頭。補完・候補・字体の一覧を読む時機はこの 1
// つの文字列から決める（#597）。
inline constexpr std::string_view guifont_command = "set guifont=";
// 字の大きさを変える Ex の命令の頭。値の候補（0.5 pt の段・D121）と面の候補はこの 1 つの文字列
// から決める（ADR 0150 の 2026-12-01 の追補の決定 4）。
inline constexpr std::string_view fontsize_command = "set fontsize=";

// 字の値の候補（command_completions の後ろに足す列）。prefix が `set guifont=` で始まるときは
// fonts の名前を `set guifont=<名前>` の形で（引数は ASCII
// の大小を区別しない前方一致・D58・#696）、 `set fontsize=` で始まるときは段の格子（8〜40 の 0.5 pt
// 刻み・D121）を `set fontsize=<値>` の形で 小さい順に（打った値で前方一致・ADR 0150 の 2026-12-01
// の追補の決定 4）。ほかは空。
[[nodiscard]] std::vector<std::string> font_value_candidates(std::string_view prefix,
                                                             const FontFamilies &fonts);
// 命令が生成した字の値の候補（段の格子の大きさ・字体の一覧の名前）のどれかと同じか（ASCII の大小は
// 区別しない）。`:` の行の巡回の焦点が生成した候補かを決める（ADR 0150 の 2026-12-01 の追補の
// 決定 3）。命令の形は読まず、生成した列と照らすだけ。
[[nodiscard]] bool listed_font_value(std::string_view command, const FontFamilies &fonts);
} // namespace nenenib::core
