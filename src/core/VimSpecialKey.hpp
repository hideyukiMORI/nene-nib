#pragma once

#include <cstdint>

namespace nenenib::core
{
// 文字ではない鍵の閉じた一覧（ADR 0012 の決定 4）。窓は WM_KEYDOWN をこの値に写すだけ。
enum class VimSpecialKey : std::uint8_t
{
    escape,
    enter,
    backspace,
    arrow_left,
    arrow_right,
    arrow_up,
    arrow_down,
    control_r,
    home,
    end,
    page_up,
    page_down,
    control_d,
    control_u,
    control_f,
    control_b,
    // Vim の NORMAL / VISUAL でだけ窓が写す矩形 VISUAL の入口（ADR 0035 の決定 9）。
    control_v,
    // Vim の窓の命令の入口（`Ctrl-w {s v w ...}`・ADR 0148 の決定 7）。INSERT では何もしない。
    control_w,
    // 数の増減 `Ctrl-a` `Ctrl-x`（ADR 0015 の決定 14）。窓は Vim の NORMAL / VISUAL でだけ写す。
    // INSERT では何もしない。
    control_a,
    control_x,
    // `Ctrl-o`（ジャンプの列を古い方へ・ADR 0152 の追補 #1037）。NORMAL でだけ効く。
    control_o,
    // `Ctrl-e` `Ctrl-y`（窓を 1 行ずつ送る・ADR 0019 の追補 #1232）。窓は Vim の NORMAL / VISUAL
    // でだけ写す。INSERT の「下 / 上の行の文字を写す」は入れない（INSERT では何もしない）。
    control_e,
    control_y,
    // `<Del>`（#1325）。NORMAL は `x`・回数を打っている途中は回数の最後の桁を消す（Vim の
    // normal_cmd_get_count）・VISUAL は `x`・オペレータの後は失敗（nv_abbrev → nv_optrans の
    // checkclearopq）・INSERT は前方の Vim の 1 文字か行末で次の行とつなぐ（ins_del）。
    delete_key,
    // `Ctrl-n` `Ctrl-p`（#1845・ADR 0169 の決定 3）。INSERT は補完を始める・次 / 前の候補へ動く
    // （VimStepCompletion.cpp）。NORMAL と VISUAL は `j` `k` と同じ（Vim の nv_down / nv_up）。窓は
    // Vim の INSERT でだけ写す（`Ctrl+P` は補完の面が開いている間だけ）。
    control_n,
    control_p,
    // `Ctrl-t`（#2194 の段 1）。INSERT は今の行の字下げを 'shiftwidth' の 1 段深く（`Ctrl-d` は
    // 1 段浅く・どちらも Vim の ins_shift）。窓は Vim の INSERT でだけ写す（ほかのモードの Ctrl+T
    // は 新しいタブ）。NORMAL と VISUAL では何もしない（Vim のタグの列は持たない）。
    control_t
};
} // namespace nenenib::core
