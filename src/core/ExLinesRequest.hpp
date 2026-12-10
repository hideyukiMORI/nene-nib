#pragma once

#include "ExLineVerb.hpp"
#include "ExRange.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::core
{
// 行を相手にする Ex の 1 命令（ADR 0168 の決定 1・5・段 3a・#2193 の段 1）。`:[range]d [x]
// [count]`・
// `:[range]y [x] [count]`・`:[range]m {address}`・`:[range]t {address}`・`:[range]j[!] [count]`・
// `:[range]> [count]`・`:[range]< [count]`・`:[line]pu[!] [x]`。evaluate_ex
// が字面だけを読んだ値で、 範囲を行に解き、本文とレジスタを書き換えるのは engine の
// vim_lines_edited の 1 本。range が空なら 今の行。register_name は打ったレジスタの名前（`:d` `:y`
// は書く名前・`:pu` は読む名前・無ければ 値なし）、count は末尾の回数（0 は engine が E939
// で断る・大きすぎる数は size_t の最大に飽和）。 destination は `:m` `:t`
// の行き先の番地（字面のまま・0 は 1 行目の上・無ければ engine が E16）、 bang は
// `:j!`（空白を入れない）と `:pu!`（上へ）、amount は `:>` `:<` の段（打った `>` `<` の
// 数）。`:[range]ret[ab][!] [8]`（#2231）は bang が `!`（空白だけの並びも Tab にする）で、range が
// 空なら本文の全体（Vim の EX_DFLALL）。tabstop は変えないので、受ける数（0 と 8）は持たない。
// どの値も単独で妥当なので公開 aggregate（CPP-003）。
struct ExLinesRequest
{
    std::optional<ExRange> range;
    ExLineVerb verb;
    std::optional<char> register_name;
    std::optional<std::size_t> count;
    std::optional<ExRange> destination = std::nullopt;
    bool bang = false;
    std::size_t amount = 1;
};
} // namespace nenenib::core
