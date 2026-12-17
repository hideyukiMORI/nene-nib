#pragma once

#include <cstdint>

namespace nenenib::core
{
// `:set` の option の扱い（#2336・ADR 0207 の決定 1・施主決定 D158）。決めるのは
// eng/vim-option-treatments.json の 1 か所で、表 vim_option_table に写る。
enum class VimOptionTreatment : std::uint8_t
{
    // 効く（今までの `:set` の道が読む）。
    active,
    // Nib の振る舞いが 1 つに決まっている。その値なら黙って受け、違う値は断る。
    fixed,
    // Nib では効き目が無い。値の型と閉じた値は検査して受け、1 行知らせ、値を覚えない。
    inert,
    // 予約（受けるが実装前）。Nib の今の振る舞いと同じ値なら黙って受け、違えば 1 行知らせる。
    reserved,
    // 断る。捨てると本文の読み方か保存の形が Vim と変わる。Nib の値があればその値だけは受ける。
    refused
};
} // namespace nenenib::core
