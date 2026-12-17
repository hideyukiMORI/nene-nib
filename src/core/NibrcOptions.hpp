#pragma once

#include "EditorSettings.hpp"
#include "ExWindowState.hpp"
#include "NibrcArgumentForm.hpp"
#include "OffsetRange.hpp"
#include "ThemeCatalog.hpp"
#include "VimOptionType.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core::detail
{
// `.nibrc` の重ねと書き直しが共用する、`:set` の引数の名前と値の引き方（#2326）。名前と型は名前の
// 表 vim_option_table（#2336）、値は Ex の評価の問いの形（`set {name}?`）で引き、別の表を持たない
// （ARC-001）。

// 窓の記憶の字下げと 'whichwrap' を settings の値に揃えた窓の状態。
[[nodiscard]] ExWindowState nibrc_window_of(const EditorSettings &settings, ExWindowState window);

// `set {name}?` の答えの `key=value`（真偽は `key=on` `key=off`）。問いにならない名前は値なし。
[[nodiscard]] std::optional<std::string> nibrc_asked_value(std::string_view name,
                                                           const EditorSettings &settings,
                                                           const ExWindowState &window,
                                                           const ThemeCatalog &themes);

// `:set` の 1 つの引数の、打った名前（`no` `inv` を落とした綴り）と option
// の鍵（名前の表の長い名前・ `features=` の名前はそのまま）。名前として読めなければ値なし（#2336
// で名前の表から引く 1 本に）。
[[nodiscard]] std::optional<std::pair<std::string, std::string>>
nibrc_spelling(std::string_view argument);

// 引数の頭の option の名前の字（`no` `inv` を含む打ったまま・`=` `!` `?` などの前まで）。
[[nodiscard]] std::string_view nibrc_option_name(std::string_view argument) noexcept;

// 1 行が値を決める option の鍵・打った綴り・行の中の範囲（`:set` の引数ごとの左から順と、
// `:colorscheme` の鍵 `colorscheme`（綴りは空））。重ねの警告と書き直しが同じ 1 本を読む。
using NibrcDecided = std::tuple<std::string, std::string, OffsetRange>;
[[nodiscard]] std::vector<NibrcDecided> nibrc_decided(std::string_view command);

// 打った綴りの option の値の型（名前の表 vim_option_table の型・`features=` の名前は
// flag・#2336）。
[[nodiscard]] VimOptionType nibrc_option_type(std::string_view typed) noexcept;

// 引数の書き方。
[[nodiscard]] NibrcArgumentForm nibrc_argument_form(std::string_view argument) noexcept;

// 引数が今の値から動かす書き方か（決定 A・型ごとの網羅の switch）。名前が読めなければ偽。
[[nodiscard]] bool nibrc_moves_value(std::string_view argument);

// 引数が問い（値を置かない）か。変えられない option に今の値を置く形（`magic` `ts=8`）は問いで
// ない（決定 B）。
[[nodiscard]] bool nibrc_asks(std::string_view argument, const EditorSettings &settings,
                              const ExWindowState &window, const ThemeCatalog &themes);

// 問いの答え `key=value` の値の部分。
[[nodiscard]] std::string_view nibrc_value_part(std::string_view asked) noexcept;
} // namespace nenenib::core::detail
