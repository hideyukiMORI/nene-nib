#pragma once

#include <cstddef>
#include <cstdint>

namespace nenenib::core
{
// NORMAL の鍵が表から引く動作の閉じた一覧（ADR 0012 の決定 5 / CPP-012）。
enum class VimAction : std::uint8_t
{
    move_left,
    move_down,
    move_up,
    move_right,
    move_line_start,
    move_line_end,
    move_next_word,
    move_previous_word,
    move_word_end,
    move_first_non_blank,
    move_screen_top,
    move_screen_middle,
    move_screen_bottom,
    move_document_first,
    move_document_last,
    // `+` と `<CR>`・`-`。次・前の行の最初の非空白（ADR 0048 の決定 9）。
    move_next_line,
    move_previous_line,
    scroll_half_down,
    scroll_half_up,
    scroll_page_down,
    scroll_page_up,
    remove_character,
    // `X`。`dh` と同じ範囲を同じ道で消す（行頭では空の範囲・失敗の印なし・Issue #206）。
    remove_character_before,
    remove_operator,
    change_operator,
    yank_operator,
    put_after,
    put_before,
    remove_to_line_end,
    change_to_line_end,
    yank_line,
    insert_before,
    insert_after,
    insert_at_line_start,
    insert_at_line_end,
    undo,
    redo,
    // 同じo/OをNORMALでは開行、VISUALでは端点交換へ写す（ADR 0028）。
    visual,
    visual_line,
    open_line_below,
    open_line_above,
    find_character_forward,
    find_character_backward,
    till_character_forward,
    till_character_backward,
    repeat_character_search,
    repeat_character_search_opposite,
    prefix_g,
    replace_character,
    open_command_line,
    // `.`。直前の変更の鍵の列を同じ経路へ再生する（ADR 0030 の決定 6）。
    repeat_change,
    // 検索（ADR 0032）。`/` `?` は入力行を開き、`n` `N` は覚えたパターン、`*` `#` は
    // キャレットの語を \<…\> にして同じ経路を通る。
    open_search_forward,
    open_search_backward,
    repeat_search,
    repeat_search_opposite,
    search_word_forward,
    search_word_backward,
    // マクロ（ADR 0046）。`q` は録画の開始と停止、`@` は再生。どちらも次の鍵が名前。
    record_macro,
    replay_macro,
    // `"`。次の鍵がレジスタの名前（ADR 0048 の決定 2）。
    select_register,
    // `<Space>` `<BS>`。行をまたぐ l h（ADR 0049 の決定 1）。
    space_right,
    space_left,
    // `W` `B` `E` と `ge` `gE`。語の移動と同じ歩き方で、WORD は空白だけで切る（Issue #222）。
    move_next_big_word,
    move_previous_big_word,
    move_big_word_end,
    move_previous_word_end,
    move_previous_big_word_end,
    // `gt` `gT`。行き先は tab_destination が決める（ADR 0057 の決定 2）。
    next_tab,
    previous_tab,
    // `gj` `gk`。画面行で上下する（ADR 0144 の決定 4）。行き先は画面行の問いで engine が解く。
    move_display_down,
    move_display_up,
    // `z` の接頭辞と、窓と wrap off の横送り `zl` `zh` `zL` `zH` `zs` `ze`（ADR 0145 の決定 5）。
    // motion ではなく画面の操作で、新しい leftcol は engine が決める。
    prefix_z,
    scroll_column_right,
    scroll_column_left,
    scroll_half_width_right,
    scroll_half_width_left,
    scroll_caret_to_left,
    scroll_caret_to_right,
    // 縦の位置合わせ `zt` `zz` `zb`（キャレットを動かさない）と `z<CR>` `z.` `z-`（行の最初の
    // 非空白へ）。先頭行は engine が決める（ADR 0146 の決定 2）。値 → 位置の表は VimKeyTable。
    align_top,
    align_center,
    align_bottom,
    align_top_first_non_blank,
    align_center_first_non_blank,
    align_bottom_first_non_blank,
    // `z+`（窓の 1 つ下の行を上へ）と `z^`（窓の 1 つ上の行を下へ）。どちらも行の最初の非空白へ
    // 動く。行の選び方は表の VimAlignedLine（ADR 0146 の決定 9）。
    align_below_window_top_first_non_blank,
    align_above_window_bottom_first_non_blank,
    // `{N}|`。行頭からの仮想桁 N の文字へ（Issue #660）。
    move_to_column,
    // `g0` `g$` `gm` `gM`。画面行の端と中・行の中（ADR 0147 の決定 1）。
    move_display_line_start,
    move_display_line_end,
    move_display_line_middle,
    move_line_middle,
    // `g^` は画面行の始まり（`g0` と同じ源）から最初の非空白へ、`g_` は行の最後の非空白へ
    // （Issue #721・ADR 0147 の決定 8）。
    move_display_line_first_non_blank,
    move_last_non_blank,
    // `g<End>` は `g$` の着地から空白を左へ越えた最後の非空白へ（`g<Home>` は `g0` と同じ動作・
    // Issue #1522・ADR 0147 の決定 9）。
    move_display_line_last_non_blank,
    // `_`。回数 − 1 行下の行の最初の非空白（Issue #976）。
    move_first_non_blank_below,
    // `J` と `gJ`。回数の行（最小 2）をつなぐ。オペレータではない（ADR 0015 の決定 9）。
    join_lines,
    join_lines_raw,
    // `~`。tildeop off の 1 文字の反転（ADR 0015 の決定 10）。g~ の後ろでは行単位、VISUAL では
    // 選択の反転。
    toggle_case_character,
    // `g~` `gu` `gU` と `>` `<`。保留するオペレータ（ADR 0015 の決定 10・11）。
    toggle_case_operator,
    lower_case_operator,
    upper_case_operator,
    shift_right_operator,
    shift_left_operator,
    // `U`。NORMAL の行の undo は未実装で、今までの表に無い鍵と同じに打ち消す。gU の後ろでは
    // 行単位（gUU）、VISUAL では選択の大文字化（ADR 0015 の決定 10）。
    undo_line,
    // `%`。対応する括弧、回数つきは本文の回数 % の行（Issue #767）。
    move_matching_pair,
    // `m`。次の鍵がマークの名前（ADR 0152 の決定 3）。
    set_mark,
    // `'` と `` ` ``。次の鍵がマークの名前で、着地は move_mark_line / move_mark_exact（決定 3）。
    prefix_mark_line,
    prefix_mark_exact,
    // マークへの移動。鍵からは引かず、`'` `` ` `` の次の鍵が名前を解いてから写す（決定 3）。
    move_mark_line,
    move_mark_exact,
    // `gv`。前の選択を選び直す。VISUAL の中では今の選択と入れ替える（ADR 0018 の追補・#1039）。
    reselect_visual,
    // `gi`。最後に INSERT を抜けた位置（`'^`）で `i` を始める（ADR 0152 の追補・#1039）。
    insert_at_last_insert,
    // `Ctrl-a` `Ctrl-x`。キャレットの上か右の数を回数だけ増減する（ADR 0015 の決定 14）。VISUAL
    // では 各行の最初の数。
    increment_number,
    decrement_number,
    // VISUAL の `g Ctrl-a` `g Ctrl-x`。行ごとに回数 × 何番目の数かだけ増減する（連番）。NORMAL では
    // Vim と同じく失敗する。
    increment_sequence,
    decrement_sequence,
    // ジャンプの列と変更の列を歩く（`Ctrl-o` `Ctrl-i`（`<Tab>`）と `g;` `g,`・ADR 0152 の追補
    // #1037）。NORMAL でだけ動き、オペレータの後ろと VISUAL では失敗する（Vim の checkclearopq）。
    jump_older,
    jump_newer,
    change_older,
    change_newer,
    // `gI`。行の 1 桁目（空白の前）で `I` と同じく INSERT に入る（ADR 0028 の追補・#1032）。
    insert_at_column_one,
    // `Ctrl-e` `Ctrl-y`。窓を回数の行だけ下 / 上へ送り、キャレットは窓の外へ出るときだけ動かす
    // （Vim の nv_scroll_line・scroll_redraw・ADR 0019 の追補 #1232）。
    scroll_line_down,
    scroll_line_up,
    // `{` `}` `(` `)`。段落と文の移動（Issue #1316・Vim の nv_findpar と nv_brace）。
    move_paragraph_backward,
    move_paragraph_forward,
    move_sentence_backward,
    move_sentence_forward,
    // `[`（prefix_bracket_back）と `]`（末尾の prefix_bracket_forward）。次の 1 鍵を取って失敗する
    // （族の `[{` `]}` `[(` `])` `[[` `]]` などは未実装・次の鍵を別の命令として流さない・#1334）。
    // `[d` `]d` だけは失敗のまま診断の跳びの効果を添える（#1939）。
    prefix_bracket_back,
    // `s` と `R`（#1436）。VISUAL では Vim の nv_subst と nv_Replace のとおり `c` に流す（`s` は
    // 種類のまま・`R` は行単位へ読み替え）。NORMAL の `s` は `cl`（Vim の nv_optrans・#768）。
    // REPLACE モードの `R` は未実装で、表に無い鍵と同じに打ち消す。
    substitute,
    replace_mode,
    // NORMAL の `&`（`:s` の繰り返し・回数は `:.,.+(N-1)s`）と `g&`（`:%s//~/&`）。Ex の `:s` と
    // 同じ vim_substituted の 1 本へ流す（ADR 0168 の決定 1）。`.` の記録には積まない（Vim の
    // nv_optrans と nv_g_cmd は redo を書かない・実測）。VISUAL の `&` は失敗、`g&` は NORMAL
    // と同じ。
    repeat_substitute,
    repeat_substitute_all,
    // `gn` `gN`（#1617）。最後の検索の当たりを文字単位の VISUAL に選ぶ（オペレータ待ちでは範囲・
    // VISUAL では選択を広げる）。検索の大分類で、範囲は vim_search_object の 1 本が決める。
    select_next_match,
    select_previous_match,
    // 表示だけの `g` の鍵（#1617 のレビュー M1・Vim の nv_g_cmd）。`ga` `g<C-g>` `g<` は情報を出す
    // だけ、`gV` は Select モードの印を変えるだけ、`gs` は眠るだけで、Nib は何も出さない。`g8` は
    // 回数 8 なら不正なバイト列を探して見つからずに鳴る（Nib の本文はいつも正しい UTF-8）。
    // 表示の大分類で、NORMAL と VISUAL は何もせず、オペレータ待ちは空の範囲に効かせる。
    show_information,
    show_character_bytes,
    // `S`（#768）。NORMAL は `cc`（Vim の nv_optrans）。VISUAL では Vim は行単位の `c` だが、
    // surround の `S{char}` に充てるので何もしない（ADR 0018 の追補・ADR 0165 の決定 5）。
    substitute_line,
    // `\`（ADR 0163 の決定 1）。次の `\` を待ち、その次の鍵がイージーモーションの動作。
    prefix_leader,
    // `gd` と `K`（ADR 0190 の決定 8）。言語サーバーへ定義と情報を問う。NORMAL で回数もオペレータ
    // も無いときだけ問いの効果を添え、状態と失敗の印は表に行が無かったときのまま（Vim の局所の
    // `gd` と `keywordprg` は入れない）。VISUAL・回数つき・オペレータの後ろは今までどおり。
    language_definition,
    language_hover,
    // `]`（#1939 で `[` と分けた）。
    prefix_bracket_forward,
    // `gl`（#1939）。キャレットの上の診断の文の全部を札で見せる。`gd` と同じく NORMAL で回数も
    // オペレータも無いときだけ効果を添え、状態と失敗の印は表に行が無かったときのまま（Vim に
    // `gl` は無く、表に無い g の鍵と同じに鳴る）。
    language_diagnostic,
    // `gr`（#1947・ADR 0191 の決定 4）。次の 1 鍵を取る接頭辞で、`grr` は参照の問い（Neovim
    // の既定）。 ほかの鍵は表に無い g の鍵と同じに失敗する（Vim の `gr{char}`
    // の仮想置換は入れない）。
    prefix_g_references,
    // `gO`（#1955・ADR 0191 の決定 5）。記号の一覧の問い（Neovim の既定）。`gd` と同じく NORMAL で
    // 回数もオペレータも無いときだけ効果を添え、歩は表に行が無かったときのまま。
    language_symbols,
    // `Z`（#2190）。次の 1 鍵を取る接頭辞で、`ZZ` は `:x`、`ZQ` は `:q!` と同じ道（Vim の
    // nv_Zet）。 ほかの鍵は失敗する。
    prefix_zet,
    // `Ctrl-^`（`Ctrl-6`・#2191 の決め 2）。回数なしは最近使った順（TabRecency）の 1 つ前のタブ
    // （Ctrl+Tab を 1 回押して離したのと同じ行き先・controller が VimTabs.recent に置く）、回数 N
    // は 帯の N 番目のタブ（`{N}gt` と同じ tab_destination）。オペレータの後ろと VISUAL
    // では失敗する （Vim の nv_hat の checkclearopq）。
    alternate_tab,
    // `g<Tab>`（#2191 の決め 2）。最近使った順の 1 つ前のタブ。回数は読まない（Vim の
    // goto_tabpage_lastused・実測 `2g<Tab>`）。
    last_tab,
    // `gc`（#1000・ADR 0165 の追補 A5）。行コメントを切り替える保留のオペレータ。`gcc` は行単位、
    // VISUAL では選択の掛かる行。
    comment_operator,
    // `ga`（#2193 の段 2・Vim の do_ascii）。表示だけの `g` の鍵と同じ大分類で、NORMAL と VISUAL で
    // 回数とオペレータの無いときだけ、キャレットの字の 1 行を頼む効果を添える。
    show_character,
    // `Ctrl-G`（#2193 の段 2・Vim の nv_ctrlg）。NORMAL でオペレータの無いときだけファイルの 1 行を
    // 頼む効果を添える。オペレータの後ろでは Vim の checkclearop と同じく失敗して打ち消す。
    show_file
};

// 動作の個数（末尾の値から導く）。動作 → 大分類の表の大きさをこれに固定し、欠落と重複を
// static_assert で落とす（CPP-012 の表と網羅性。VimStep.cpp）。新しい値は末尾に足す。
constexpr std::size_t vim_action_count = static_cast<std::size_t>(VimAction::show_file) + 1;
} // namespace nenenib::core
