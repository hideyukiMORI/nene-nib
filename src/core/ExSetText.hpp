#pragma once

#include <string>
#include <string_view>

namespace nenenib::core::detail
{
// `:set` と `:colorscheme` の行の字の読み（#2326・Vim 9.1 の実測は tests/unit/NibrcTests.cpp
// の注）。 Vim は `:set` の引数の間の Tab を空白と同じに区切り、`"`
// から行末までを注釈として読む（値の途中の `so=4"x` も注釈・`\"` は注釈にしない）。`:colorscheme`
// の名前の後ろの `"` も注釈。map 系の右辺の
// `"` は注釈にしない（ここを通らない）。

// 引数を区切る空白か（空白と Tab）。
[[nodiscard]] constexpr bool ex_set_blank(char letter) noexcept
{
    return letter == ' ' || letter == '\t';
}

// 頭と尾の空白と Tab を落とした字（Ex の行と引数の読み）。
[[nodiscard]] std::string_view ex_trimmed(std::string_view text) noexcept;

// 行末の注釈（`\` の付かない最初の `"` から後ろ）と、その前の空白と Tab を落とした字。
[[nodiscard]] std::string_view ex_uncommented(std::string_view text) noexcept;

// Tab を落とした字（Tab を読む行の制御文字の検査に渡す）。
[[nodiscard]] std::string ex_without_tabs(std::string_view text);

// Tab を読む命令（`:set` 系と `:colorscheme`）の行か。範囲は見ない（範囲つきの行は後で断られる）。
// 行の頭の空白の後の命令の名前で決める。is_set_name は `:set` 系の名前の判定（ExResult.cpp の 1
// 本）。
[[nodiscard]] bool ex_reads_tabs(std::string_view text,
                                 bool (*is_set_name)(std::string_view) noexcept);
} // namespace nenenib::core::detail
