#pragma once

#include "EasyMotionState.hpp"
#include "VimBlockExtent.hpp"
#include "VimBlockInsert.hpp"
#include "VimCharacterSearch.hpp"
#include "VimCompletionOffer.hpp"
#include "VimCount.hpp"
#include "VimIndentMarks.hpp"
#include "VimInputWait.hpp"
#include "VimInsertCompletion.hpp"
#include "VimInsertRepeat.hpp"
#include "VimInsertRestart.hpp"
#include "VimInsertRestartPhase.hpp"
#include "VimInsertStart.hpp"
#include "VimKey.hpp"
#include "VimMacroRecording.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimNumberedRegisters.hpp"
#include "VimOperatorColumns.hpp"
#include "VimPendingOperator.hpp"
#include "VimRegisterCount.hpp"
#include "VimRegisterSelection.hpp"
#include "VimRegisterSnapshot.hpp"
#include "VimRepeatRecord.hpp"
#include "VimSearchHighlight.hpp"
#include "VimSearchSnapshot.hpp"
#include "VimSubstituteMemory.hpp"
#include "VimWantedColumn.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::core
{
// Vim の状態（ADR 0012 の決定 1）。本文・キャレット・履歴は持たない（所有は
// EditorState・ARC-004）。 wanted_column
// が空なら「いまの桁」を欲しい列として使う。どの値も単独で妥当な公開 aggregate。
struct VimState
{
    VimMode mode;
    std::optional<VimCount> count;
    std::optional<VimPendingOperator> pending;
    std::optional<VimInputWait> input_wait;
    // `"{name}` で選んだレジスタ（ADR 0048 の決定 2）。回数と同じく命令が完了するまで持ち、
    // vim_resting_from で消える（`register` は予約語なので selected_register）。
    std::optional<VimRegisterSelection> selected_register;
    std::optional<VimCharacterSearch> last_character_search;
    // 直前の検索（文字列・向き・解析結果の不変値、ADR 0102）。`n` / `N` がこれを使い、
    // 見つからなかった検索も覚える（次の `n` が同じ失敗を繰り返すのが Vim と同じ・実測）。
    std::optional<VimSearchSnapshot> last_search;
    // 検索の当たりを強調するか（ADR 0037 の決定 1）。既定は on で、Ex の `:set (no)hlsearch` と
    // `:nohlsearch` だけが変え、検索の鍵が suspended を on へ戻す。永続化はしない。
    VimSearchHighlight highlight;
    // 検索の入力中に当たりを preview として見せるか（ADR 0041 の決定 6）。既定は true で、
    // Ex の `:set (no)incsearch` だけが変える。engine はこれを読まず、hlsearch
    // と同じく永続化しない。
    bool incsearch;
    std::optional<VimWantedColumn> wanted_column;
    // Ctrl-d / Ctrl-u に明示した window-local な移動量。現在の viewport ではなく、次の
    // half-page command に残る Vim の 'scroll' に相当する値（ADR 0019 の決定 6）。
    std::optional<VimCount> scroll_lines;
    std::optional<VimInsertRepeat> insert_repeat;
    // `.` の記録（ADR 0030 の決定 1）。recording はいま組み立て中の命令の鍵、last_change は
    // 確定した直前の変更。どちらも vim_step の 1 か所だけが書き換える。
    std::optional<VimRepeatRecord> recording;
    std::optional<VimRepeatRecord> last_change;
    // `.` が矩形の変更を再生しているあいだだけ値を持つ（ADR 0035 の決定 7）。固定 Vim の
    // redo_VIsual_busy と同じで、再生の矩形は左上と幅を「選択の角」ではなく記録から取る
    // （短い行へ畳まれた角からは幅が読めない・Issue #112 で実測）。
    std::optional<VimBlockExtent> replayed_block;
    VimRegisterSnapshot unnamed_register;
    // 名前つきレジスタとマクロ（ADR 0046 の決定 1・ADR 0048 の決定 1・6）。registers は a〜z の
    // 本文の表（マクロも本文で持つ）、macro_recording は `q{a-z}` から `q` までの録画中の鍵、
    // last_macro は `@@` が繰り返す直前の名前。`.` の記録とは独立で、どれも鍵を食べ終わっても
    // （vim_resting_from でも）保つ。
    VimNamedRegisters registers;
    // 数字レジスタ `"0`〜`"9` と小削除 `"-`（ADR 0050 の決定 1）。名前つきと同じく
    // vim_resting_from が持ち越し、書くのは registers_written だけ。
    VimNumberedRegisters numbered;
    VimRegisterSnapshot small_delete;
    // `"+` `"*` の写し（ADR 0051 の決定 2）。controller が vim_clipboard_loaded で OS の本文を
    // 置き、engine は普通のレジスタとして読む。selected_register と同じく命令が終わると消え
    // （vim_resting_from は持ち越さない）、OS が正のままである。
    VimRegisterSnapshot clipboard;
    std::optional<VimMacroRecording> macro_recording;
    std::optional<char> last_macro;
    // `:set clipboard=unnamed` の有無（ADR 0051 の追補（#848）の決定 B と 2026-12-09 の追補）。
    // engine の入力で、engine は書かない。正本は設定（EditorSettings.clipboard_unnamed・既定オン）
    // で、application の EditorState が構築と設定の写しの 2 か所で置く。ここの既定の false は
    // engine だけを動かす試験の値（本物の Vim の -u NONE と同じ）。真なら無名への書きを OS へも
    // 出し、`p` `P` の直前に OS の本文を無名へ読む。
    bool clipboard_unnamed = false;
    // 検索が本文の端で折り返すか（Vim の 'wrapscan'・#1561）。既定は真（Vim と同じ）で、Ex の
    // `:set (no)wrapscan` `ws` だけが変える。incsearch と同じく窓に 1 つで、設定ファイルにも
    // セッションにも入れない。読むのは検索の鍵（search_from）と incsearch の preview。
    bool wrapscan = true;
    // `J` と `:j` が文の終わり（`.` `?` `!`）の後に空白を 2 つ入れるか（Vim の
    // 'joinspaces'・#2367・ 施主決定 D178）。既定は真（Vim 9.1 と同じ）で、Ex の `:set
    // (no)joinspaces` `js` だけが変える。 wrapscan と同じく窓に 1
    // つで、設定ファイルにもセッションにも入れない。読むのは detail::join_spacing の 1 か所。
    bool joinspaces = true;
    // `.` が VISUAL の変更を再生しているあいだ真（Vim の redo_VIsual_busy・#1039）。再生の VISUAL
    // を 抜けても前の選択（`gv`）を置き換えない（実測）。立てるのは `.` の 1 か所、持ち越すのは
    // vim_step の 1 か所で、再生の鍵が VISUAL にいるあいだだけ続く。
    bool redoing_visual = false;
    // INSERT を始めた位置（#1040）。INSERT の最初の鍵が vim_step の入口でキャレットから置き、
    // INSERT を離れる（vim_resting_from）か入力を捨てる（input_discarded）と消える。
    std::optional<VimInsertStart> insert_start = std::nullopt;
    // 矩形の `I` `A` `c` `C` で入った INSERT のあいだだけ値を持つ（ADR 0035 の追補 #1042）。Esc が
    // 1 行目に打った本文を残りの行へ写す。立てるのは矩形の入口、消えるのは
    // vim_resting_from（Esc）と入力を捨てる input_discarded。INSERT の中の移動では消えない（Esc の
    // 行が 1 行目なら写す・固定 Vim の op_insert・実測）。
    std::optional<VimBlockInsert> block_insert = std::nullopt;
    // `"{name}` の前に打った回数（Vim の opcount・#1319）。回数と選んだレジスタが両方残る
    // あいだだけ値を持ち、`"` の後の桁は数え直して掛ける（`5"a0` の `0` は桁でなく行頭・
    // `2"a3dd` は 6 行）。置くのは selected_register と `Ctrl-w` の後ろの桁（window_counted・
    // `2<C-w>3>` は 6・ADR 0148 の 2026-11-22 の追補）、消すのは vim_step の 1 か所。
    std::optional<VimRegisterCount> register_count = std::nullopt;
    // VISUAL のオペレータが最後に覚えた範囲の仮想桁（Vim の oap->start_vcol / end_vcol・#1436）。
    // 文字単位と行単位の VISUAL の `A` が読む。書くのは VISUAL のオペレータの 1 か所
    // （visual_operation_noted）で、鍵を食べ終わっても（vim_resting_from）残す。
    VimOperatorColumns operator_columns{};
    // INSERT の `Ctrl-o` の始め直す印（ADR 0182 の決定 1）。立てるのは `Ctrl-o`、段を進めるのは
    // vim_step の出口の 1 か所（insert_restart_noted）、始め直すのは vim_restarted_insert。
    // vim_resting_from が waiting と due を持ち越し（NORMAL の Esc も消さない）、restarted は
    // 持ち越さない。消すのは INSERT へ入る命令（決定 4）・割り込み・タブの切り替え（決定 8）。
    std::optional<VimInsertRestart> insert_restart = std::nullopt;
    // INSERT へ入る前の直前の変更（Vim の old_redobuff・ADR 0182 の決定 6）。`<C-o>.` が読む。
    // 置くのは vim_recorded（INSERT へ入る命令と始め直した後の最初の打鍵）だけ。
    std::optional<VimRepeatRecord> change_before_insert = std::nullopt;
    // 前の置換（`:s` の族・ADR 0168 の決定 1〜3）。直前の検索と同じく窓に 1
    // つで、鍵を食べ終わっても （vim_resting_from でも）保つ。書くのは vim_substituted の 1
    // か所。打鍵ごとの写しを軽くする ため不変の値を共有する。
    std::shared_ptr<const VimSubstituteMemory> last_substitute = nullptr;
    // 字下げを写した行にまだ何も打っていないか（Vim の did_ai・#1086）。立てるのは autoindent の
    // 改行・`o` `O`・行単位の `c`、保つのは消す鍵（消した後の桁が 2 以上）・端で動かない矢印・
    // 空のレジスタの `Ctrl-r`、ほかの鍵は消す（auto_indent_noted の 1 か所）。真のまま Esc・上下・
    // `Ctrl-o` を打つと、その行の字下げを消す。vim_resting_from と input_discarded は持ち越さない。
    bool auto_indented = false;
    // この INSERT で打ったばかりの空白か（Vim の inserted_space・#1991 の段 B・ADR 0196 の
    // 2026-12-10 の追補の決定 4）。'softtabstop' の `<BS>` が 1 個ずつ消すかを決める。鍵の後に
    // 立てる・消すのは typed_space_noted の 1 か所、'softtabstop' の枝の `<BS>` は soft_tab_erased
    // が消す。vim_resting_from と input_discarded は持ち越さない。
    bool typed_space = false;
    // 'smartindent' と `Ctrl-d` の字下げの印（#2194 の段 1・VimIndentMarks の注釈）。
    VimIndentMarks indent_marks{};
    // イージーモーションの印が出ているあいだの値（ADR 0163 の決定 4）。input_wait が EasyMotionKind
    // のときだけ値を持ち、置くのは跳び先が 2 つ以上のとき、絞るのは easymotion_step。命令の途中の値
    // なので vim_resting_from は持ち越さず、待ちを終える所（finished_input_wait）と組み立て中の
    // 入力を捨てる所でも消える。
    std::optional<EasyMotionState> easy_motion = std::nullopt;
    // INSERT の補完の候補の写し（#1845・ADR 0169 の決定 3）。controller が補完を始める鍵の直前に
    // vim_completion_offered で置き、その鍵の歩（補完を始める completion_stepped）が消す。鍵を
    // またいで持たない（`"+` の写しと同じ）。鍵が拒まれて歩に届かなかったときは、controller の
    // close_completion が vim_completion_settled で消す。
    std::shared_ptr<const VimCompletionOffer> completion_offer = nullptr;
    // 開いている INSERT の補完（#1845）。立てるのは補完を始めた Ctrl-n / Ctrl-p、動かすのは次の
    // Ctrl-n / Ctrl-p、消すのは Ctrl-e（元の接頭辞へ戻す）・Ctrl-y とほかの鍵（確定・
    // completion_settled の 1 か所）・組み立て中の入力を捨てる input_discarded。INSERT の外では
    // 値を持たない（vim_resting_from は持ち越さない）。
    std::shared_ptr<const VimInsertCompletion> insert_completion = nullptr;
    // `":` の本文（最後に打って確定した Ex の行・Vim の last_cmdline・#2192）。書くのは controller
    // が Ex の行を履歴に足す 1 か所（vim_command_line_remembered）だけで、再生・`map` の右辺・`@:`
    // が 確定した行は書かない（打った鍵が無い）。鍵を食べ終わっても（vim_resting_from でも）保つ。
    // 空なら `":` は空のレジスタ。
    std::shared_ptr<const std::string> last_command_line = nullptr;
    // `".` の鍵（最後に挿入した鍵・Vim の get_last_insert・#769）。源は `.` の記録（recording）の
    // INSERT の鍵で、INSERT を離れる鍵（Esc・`Ctrl-o`）の記録の 1 か所（insert_recording）が、記録の
    // 頭の insert_record_from 個（INSERT へ入る命令の鍵）を除いた鍵を置く。閉じタグ・補完・`Ctrl-r`
    // が入れた字も `.` と同じく入る。本文で持たないのは、文字として入れた制御文字（貼り付け・
    // `Ctrl-r a` の中身の Esc など）と鍵の Esc を本文では分けられないから（流し直しの `".p`
    // `<C-r>.` は `.` と同じ鍵を流す）。読む本文は vim_inserted_text で作る。鍵を食べ終わっても
    // （vim_resting_from でも）保つ。空のポインタは「まだ挿入していない」。
    std::shared_ptr<const std::vector<VimKey>> last_insert = nullptr;
    // INSERT のあいだの `.` の記録の頭の鍵の数（Vim の new_insert_skip・#769）。INSERT
    // へ入った鍵と、 矢印の後に記録を `i` から取り直した鍵（restarted_insert）が置く。INSERT
    // の外では読まない。
    std::size_t insert_record_from = 0;
    // INSERT の `<C-g>U` を打った直後か（Vim の dont_sync_undo・#2128 の段 1）。次の鍵が同じ行の
    // 中の `<Left>` `<Right>` なら INSERT を切らない（arrow_kept）。立てるのは `<C-g>U`、どの鍵の
    // 後も 1 鍵で消える（arrow_keep_settled）。vim_resting_from と input_discarded は持ち越さない。
    bool arrow_keeps_insert = false;
};

// 鍵を 1 つ食べ終わったあとの NORMAL。回数・オペレータ・欲しい列は空で、無名レジスタだけ残る。
// Vim モードに入るときも、通常モードへ戻して保留を捨てるときも、この 1 つの形に寄せる。
[[nodiscard]] inline VimState vim_resting_state(VimRegisterSnapshot unnamed_register)
{
    return VimState{VimMode::normal,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    vim_default_highlight,
                    vim_default_incsearch,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    std::move(unnamed_register),
                    VimNamedRegisters{},
                    VimNumberedRegisters{},
                    VimRegisterSnapshot::from(VimRegister{"", VimRegisterKind::uninitialized}),
                    VimRegisterSnapshot::from(VimRegister{"", VimRegisterKind::uninitialized}),
                    std::nullopt,
                    std::nullopt};
}

// rawの入口は一度だけ防御コピーし、snapshotを受ける正典へ渡す。
[[nodiscard]] inline VimState vim_resting_state(const VimRegister &unnamed_register)
{
    return vim_resting_state(VimRegisterSnapshot::from(unnamed_register));
}

// 通常の鍵の完了は 'scroll' の明示値と直前の文字検索・検索パターンと強調・incsearch
// の有無とマクロ（ADR 0046）を捨てない。 Vim モードへ初めて入る 初期化だけが vim_resting_state
// を直接使い、空の値から始める。文字待ちは持ち越さない。
[[nodiscard]] inline VimState vim_resting_from(const VimState &state,
                                               VimRegisterSnapshot unnamed_register)
{
    VimState next = vim_resting_state(std::move(unnamed_register));
    next.scroll_lines = state.scroll_lines;
    next.last_character_search = state.last_character_search;
    next.last_search = state.last_search;
    next.highlight = state.highlight;
    next.incsearch = state.incsearch;
    next.clipboard_unnamed = state.clipboard_unnamed;
    next.wrapscan = state.wrapscan;
    next.joinspaces = state.joinspaces;
    next.registers = state.registers;
    next.numbered = state.numbered;
    next.small_delete = state.small_delete;
    next.macro_recording = state.macro_recording;
    next.last_macro = state.last_macro;
    next.operator_columns = state.operator_columns;
    // 印は命令が終わるまで持ち越す（ADR 0182 の決定 2）。始め直した後の印（restarted）は INSERT
    // を離れたら消える。
    if (state.insert_restart.has_value() &&
        state.insert_restart.value().phase != VimInsertRestartPhase::restarted)
    {
        next.insert_restart = state.insert_restart;
    }
    next.change_before_insert = state.change_before_insert;
    next.last_substitute = state.last_substitute;
    next.last_command_line = state.last_command_line;
    next.last_insert = state.last_insert;
    return next;
}

[[nodiscard]] inline VimState vim_resting_from(const VimState &state,
                                               const VimRegister &unnamed_register)
{
    return vim_resting_from(state, VimRegisterSnapshot::from(unnamed_register));
}

// Vim の window-local 'scroll' は実際の表示高が変わったときだけ半画面の既定へ戻る。
// 同じ高さの通知は状態を変えない（ADR 0019 の決定 6）。
[[nodiscard]] inline VimState vim_after_resize(const VimState &state, std::size_t before,
                                               std::size_t after)
{
    if (before == after)
    {
        return state;
    }
    VimState next = state;
    next.scroll_lines = std::nullopt;
    return next;
}
} // namespace nenenib::core
