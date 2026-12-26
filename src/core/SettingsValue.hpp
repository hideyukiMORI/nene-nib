#pragma once

#include <cstdint>

namespace nenenib::core
{
// 設定の面の、オン・オフでない値の行（#454 の案の土台・ADR 0170 の決定 5）。値を上下に送る。
// font_family は字体の一覧（OS の port）が要るので、段 1 では表示だけ（送らない）。
enum class SettingsValue : std::uint8_t
{
    theme,
    ui_language,
    font_family,
    font_size,
    finder_preview,
    // キャレットの動きの時間（ADR 0192・段の上下・20 ms ずつ）。
    caret_motion_time,
    // インデントガイドの形（ADR 0193 の決定 4）。単色 / 虹と強める段は選択、色の数（3〜6）と段の幅
    // （2 / 4 / 8）は段の上下。
    indent_guide_style,
    indent_guide_color_count,
    indent_guide_highlight_current,
    indent_guide_width,
    // 枠の「広げる / 狭める」の 1 回分（ADR 0148 の 2026-11-23 の追補・#1972・段の上下・1
    // 升ずつ）。
    pane_resize_step,
    // Vim の回数なしの `Ctrl-w > < + -` が 1 回分に従うか（2 つの選択肢を巡る・#1972）。
    pane_resize_step_vim,
    // 不可視文字の種類ごとの形（ADR 0193 の決定 4・#1977・settings.v7）。改行・Tab・全角空白は
    // 「出す / 出さない」の選択、空白は「出さない / 行末だけ / 全部」の選択。
    list_eol,
    list_tab,
    list_wide_space,
    list_space,
    // Vim の字下げの既定（ADR 0196 の 2026-12-09 の追補・#1991・settings.v8）。幅は段の上下
    // （1〜16 の 1 ずつ）、空白か Tab かは選択。
    shift_width,
    expand_tab,
    // Tab の幅の既定（ADR 0034 の 2026-12-24 の追補・#2463・settings.v9）。幅と同じ段の上下。
    tab_stop,
    // Vim のモードで重なる 9 つの鍵の答え（ADR 0210・#2476・settings.v9 の `vim_keys`）。Vim /
    // Windows の選択で、まだ答えていない ask は効いている側の Vim を見せる。vim_keys_list
    // は値ではなく、同じ 表の面を開く押す物の行。
    vim_keys,
    vim_keys_list,
    // タイプライターの音の種類（ADR 0211・#2249）。設定の鍵を持たず、`features=` の種類の名前を選ぶ
    // 欄で、音の入っていないビルドでは行を出さない。
    typing_sound_kind
};
} // namespace nenenib::core
