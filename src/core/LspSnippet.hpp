#pragma once

#include "LspSnippetStop.hpp"
#include "SnippetPlacement.hpp"
#include "SnippetVariable.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// LSP のスニペット形式（`insertTextFormat=2`）の本文を読んだ結果（ADR 0190 の決定 4・ADR 0200 の
// 2026-12-11 の追補・#2258）。text は印を外した平文、stops は場所の列で、回る順（1, 2, … の後に
// 最後の場所 0）。`$0` が無ければ text の終わりに 0 を足す。同じ番号の印が 2 か所以上なら、本文の
// 最初の 1 か所だけを場所にする（ほかは既定の字のまま・鏡の連動は限界）。壊れた形（閉じていない
// `${`）と上限を越えた形は stops が空（平文として入れる）。公開 aggregate（CPP-003）。
struct LspSnippet
{
    std::string text;
    std::vector<LspSnippetStop> stops;
};

// 場所の数と入れ子の深さの上限。越えたら平文（stops が空）。
inline constexpr std::size_t lsp_snippet_stop_limit = 64;
inline constexpr std::size_t lsp_snippet_depth_limit = 16;
// 変数を埋めた平文と、入れる形に写した字の大きさの上限（1 MiB・自分のスニペットのファイルの上限と
// 同じ・本文の上限 64 KiB の 16 倍・#2264 の 2 回目のレビュー M2・ADR 0205 の決定 6）。変数の値で
// 越えるなら変数を埋めずに読み直し、写しで越えるなら字下げを足さずに写す。
inline constexpr std::size_t lsp_snippet_text_limit = std::size_t{1} << 20U;

// 文法を読む core の 1 本。`$0` `$1` `${1}` と変数 `$NAME` `${NAME}` は消し、`${1:x}` `${NAME:x}`
// は 中身 x を残す（入れ子も同じ）。選択 `${1|a,b|}` は最初の a を残す。変換 `${1/re/fmt/opts}` と
// `${NAME/re/fmt/opts}` は落とす（場所にしない）。`\$` `\}` `\\` は後ろの 1 文字にする。タブ
// ストップは `$` の後ろの数字だけ（`$1abc` は `abc`）、変数は英字か `_` で始まる英数字と `_`。
// 閉じていない印・名前の無い `$` はそのまま残す。
[[nodiscard]] LspSnippet lsp_snippet(std::string_view snippet);

// 変数の値つきで読む（自分で登録するスニペット・ADR 0205 の決定 6）。variables に在って値が空で
// ない変数は、`$NAME` `${NAME}` がその値になり、`${NAME:x}` は既定の字 x（中の場所も）の代わりに
// その値になる。ほかは lsp_snippet と同じ（variables が空なら同じ結果）。
[[nodiscard]] LspSnippet lsp_snippet(std::string_view snippet,
                                     std::span<const SnippetVariable> variables);

// 印を外した平文だけ（lsp_snippet の text と同じ）。
[[nodiscard]] std::string lsp_snippet_text(std::string_view snippet);

// 入れる形への写し（LSP の `insertTextMode` の既定 `adjustIndentation`）。CR を落とし、改行を
// placement.newline にして、2 行目からの各行の頭に placement.indent を足し、その行の頭に続く `\t`
// を字下げの 1 段 placement.tab_step に写す（#2264 のレビュー n1）。1 行目と行の途中の `\t` は
// 変えない。場所の範囲も同じに写す。
[[nodiscard]] LspSnippet lsp_snippet_placed(std::string_view text,
                                            std::span<const LspSnippetStop> stops,
                                            const SnippetPlacement &placement);
} // namespace nenenib::core
