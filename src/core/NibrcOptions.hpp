#pragma once

#include "EditorSettings.hpp"
#include "OffsetRange.hpp"
#include "ExWindowState.hpp"
#include "ThemeCatalog.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core::detail
{
// `.nibrc` の重ねと書き直しが共用する、`:set` の引数の名前と値の引き方（#2326）。名前と値は Ex の
// 評価の問いの形（`set {name}?`）で引き、option の名前の表を別に持たない（ARC-001）。

// 窓の記憶の字下げと 'whichwrap' を settings の値に揃えた窓の状態。
[[nodiscard]] ExWindowState nibrc_window_of(const EditorSettings &settings, ExWindowState window);

// 「〜ですか」の候補に並べる option の名前（`:` の入力行の補完の `set ` の候補から・`no` の形も）。
[[nodiscard]] std::vector<std::string> nibrc_option_names();

// `set {name}?` の答えの `key=value`（真偽は `key=on` `key=off`）。問いにならない名前は値なし。
[[nodiscard]] std::optional<std::string> nibrc_asked_value(std::string_view name,
                                                           const EditorSettings &settings,
                                                           const ExWindowState &window,
                                                           const ThemeCatalog &themes);

// `:set` の 1 つの引数の、打った名前（`no` `inv` を落とした綴り）と option の鍵（問いの答えの長い
// 名前）。名前として読めなければ値なし。
[[nodiscard]] std::optional<std::pair<std::string, std::string>>
nibrc_spelling(std::string_view argument, const EditorSettings &settings,
               const ExWindowState &window, const ThemeCatalog &themes);

// 引数の頭の option の名前の字（`no` `inv` を含む打ったまま・`=` `!` `?` などの前まで）。
[[nodiscard]] std::string_view nibrc_option_name(std::string_view argument) noexcept;

// 1 行が値を決める option の鍵・打った綴り・行の中の範囲（`:set` の引数ごとの左から順と、
// `:colorscheme` の鍵 `colorscheme`（綴りは空））。重ねの警告と書き直しが同じ 1 本を読む。
using NibrcDecided = std::tuple<std::string, std::string, OffsetRange>;
[[nodiscard]] std::vector<NibrcDecided> nibrc_decided(std::string_view command,
                                                      const EditorSettings &settings,
                                                      const ExWindowState &window,
                                                      const ThemeCatalog &themes);

// 問いの答え `key=value` の値の部分。
[[nodiscard]] std::string_view nibrc_value_part(std::string_view asked) noexcept;
} // namespace nenenib::core::detail
