#pragma once

#include "VimOptionTreatment.hpp"
#include "VimOptionType.hpp"

#include <string_view>

namespace nenenib::core
{
// `:set` の名前の表の 1 行（#2336・ADR 0207 の決定 2）。vim_default は Vim 9.1 の `-u NONE -N` の
// 既定（真偽は `on` `off`・この機械の場所を含む既定は持たない）。values は閉じた値（choice と list
// は `,` 区切り・letters は字を並べた 1 本）、empty は空の値を Vim が受けるか。nib_value は
// fixed・refused で黙って受ける値と、reserved で Nib が今そう振る舞う値（`|` の後ろは同じ意味の
// 別の書き方）。nib_only は Vim に無い Nib だけの option（短い名前と型だけを持つ）。
struct VimOptionRow
{
    std::string_view name;
    std::string_view short_name;
    VimOptionType type;
    VimOptionTreatment treatment;
    std::string_view vim_default;
    bool vim_default_known;
    std::string_view values;
    bool empty;
    std::string_view nib_value;
    bool nib_value_known;
    bool nib_only;
    // 数の option が負の値を受けるか（Vim の実測・受けなければ E487・#2336 のレビュー 5）。
    bool negative;
};
} // namespace nenenib::core
