#pragma once

#include "CompletionDirection.hpp"
#include "DiagnosticCommand.hpp"
#include "EasyMotionKind.hpp"
#include "ExLinesRequest.hpp"
#include "ExRange.hpp"
#include "ExRangeWalk.hpp"
#include "ExReadRequest.hpp"
#include "ExSubstituteRequest.hpp"
#include "LanguageQueryKind.hpp"
#include "SubstituteConfirmation.hpp"
#include "SubstituteMatch.hpp"
#include "SubstituteResult.hpp"
#include "VimAction.hpp"
#include "VimBlockInsert.hpp"
#include "VimBlockRange.hpp"
#include "VimCharacterSearchInvocation.hpp"
#include "VimExLocation.hpp"
#include "VimIndentMarks.hpp"
#include "VimInsertCompletion.hpp"
#include "VimJoinSpacing.hpp"
#include "VimKeyTable.hpp"
#include "VimLastVisual.hpp"
#include "VimLayoutNeed.hpp"
#include "VimLineEndStop.hpp"
#include "VimMotionRange.hpp"
#include "VimNumberedRule.hpp"
#include "VimPutSide.hpp"
#include "VimScreenPosition.hpp"
#include "VimScrollDirection.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchSnapshot.hpp"
#include "VimStep.hpp"
#include "VimTextObjectCancel.hpp"
#include "VimTextObjectSpan.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// VimStep の群（ADR 0158 の決定 3）が翻訳単位をまたいで呼ぶ関数の宣言と、2 つ以上の群が使う定数。
// src/core/VimStep*.cpp だけが include する。
namespace nenenib::core::detail
{
[[nodiscard]] std::optional<VimMotion> laid_out_motion(const VimEditorView &view, VimAction action);
[[nodiscard]] LineNumber shifted_line(LineNumber line, std::size_t amount, std::size_t total,
                                      VimScrollDirection direction) noexcept;
[[nodiscard]] VimStep page_step(const VimState &state, const VimEditorView &view,
                                VimScrollDirection direction);
[[nodiscard]] bool page_stays(const VimEditorView &view, VimScrollDirection direction);
[[nodiscard]] VimStep scroll_action(const VimState &state, const VimEditorView &view,
                                    VimAction action);
[[nodiscard]] VimStep input_action(const VimState &state, const VimEditorView &view,
                                   VimAction action);
[[nodiscard]] VimStep tab_action(const VimState &state, const VimEditorView &view, VimAction action,
                                 VimStep refused);
[[nodiscard]] VimStep requested_layout(const VimState &state, const VimLayoutNeed &need);
[[nodiscard]] VimStep horizontal_action(const VimState &state, const VimEditorView &view,
                                        VimAction action);
[[nodiscard]] VimStep aligned_screen(const VimState &state, const VimEditorView &view,
                                     VimAction action);
[[nodiscard]] std::expected<VimEditorView, VimLayoutNeed>
display_view(const VimState &state, const VimEditorView &view, VimAction action);
[[nodiscard]] std::optional<VimStep>
requested_viewport(const VimState &state, const VimEditorView &view, VimAction action);
[[nodiscard]] bool counts_as_digit(const VimState &state, char32_t key) noexcept;
[[nodiscard]] VimStep counted(const VimState &state, char32_t key);
// `<Del>` が回数の最後の桁を消す鍵か（Vim の normal_cmd_get_count の `count0 != 0`・#1325）。
[[nodiscard]] bool drops_count_digit(const VimState &state, const VimKey &key) noexcept;
// 回数の最後の桁を消す（`12<Del>` は 1・`3<Del>` は回数なし）。
[[nodiscard]] VimStep count_digit_dropped(const VimState &state);
// `<Home>` の前に回数とオペレータの回数を捨てる（`1|` に写す・Vim の nv_home・#1505）。
[[nodiscard]] VimState home_uncounted(const VimState &state);
[[nodiscard]] VimStep window_started(const VimState &state);
// イージーモーション（ADR 0163・VimStepEasyMotion.cpp）。leader_step は `\` の次の鍵、
// leader_leader_step は `\\` の次の鍵（動作）、easymotion_awaited は f F s の文字か印の鍵。
// exact_jump は跳び先へ `` ` `` と同じ着地で飛ぶ（VimStep.cpp）。
// `\` の 1 回目（回数・レジスタの名指しを捨てて待つ）と、`\` `\\` を待っているか（`.` の記録は
// この待ちの鍵を積まない・ADR 0163 の追補 2026-11-17 の 3）。
[[nodiscard]] VimStep leader_started(const VimState &state);
[[nodiscard]] bool waits_for_leader(const VimState &state) noexcept;
[[nodiscard]] VimStep leader_step(const VimState &state, const VimEditorView &view,
                                  const VimKey &key);
[[nodiscard]] VimStep leader_leader_step(const VimState &state, const VimEditorView &view,
                                         const VimKey &key);
[[nodiscard]] VimStep easymotion_awaited(const VimState &state, const VimEditorView &view,
                                         EasyMotionKind kind, const VimKey &key);
[[nodiscard]] VimStep exact_jump(const VimState &state, const VimEditorView &view, Offset landing);
// 待ちに当たらなかった鍵を、待ちを捨てて普通の鍵として流し直す（VimStep.cpp）。
[[nodiscard]] VimStep rerouted(const VimState &state, const VimEditorView &view, const VimKey &key);
// 1 鍵を待つ接頭辞の後ろの Esc は打ち消し、ほかの鍵は refused（#1369・VimStep.cpp）。
[[nodiscard]] VimStep escaped_or_refused(const VimState &state, const VimKey &key, VimStep refused);
[[nodiscard]] VimStep escaped_or_refused(const VimState &state, const VimKey &key);
[[nodiscard]] bool searches_forward(VimCharacterSearchKind kind) noexcept;
[[nodiscard]] VimCharacterSearchKind opposite(VimCharacterSearchKind kind) noexcept;
[[nodiscard]] std::optional<Offset>
character_search_position(const VimEditorView &view, const VimState &state,
                          VimCharacterSearch search, VimCharacterSearchInvocation invocation);
[[nodiscard]] Offset wrapped_forward(const TextBuffer &text, Offset caret, std::size_t count,
                                     VimLineEndStop stop);
[[nodiscard]] Offset wrapped_backward(const TextBuffer &text, Offset caret, std::size_t count,
                                      VimLineEndStop stop);
[[nodiscard]] LineNumber last_view_line(const VimEditorView &view) noexcept;
[[nodiscard]] LineNumber screen_line(const VimEditorView &view, VimScreenPosition position,
                                     std::size_t count) noexcept;
[[nodiscard]] LineNumber document_line(const TextBuffer &text, std::size_t count) noexcept;
[[nodiscard]] VimScreenPosition screen_position_of(VimMotion motion) noexcept;
[[nodiscard]] VimMotionLanding row_landing_in(const VimEditorView &view, VimMode mode);
[[nodiscard]] Offset column_landing(const TextBuffer &text, LineNumber line, std::size_t count,
                                    VimMode mode);
[[nodiscard]] std::optional<LineNumber> percent_line(const TextBuffer &text, std::size_t count);
[[nodiscard]] std::optional<Offset> paragraph_or_sentence(const TextBuffer &text, Offset caret,
                                                          VimMotion motion, std::size_t count);
[[nodiscard]] Offset mark_landing_of(const VimEditorView &view, VimMotion motion, VimMode mode);
[[nodiscard]] Offset moved_by(const VimEditorView &view, const VimState &state, VimMotion motion);
[[nodiscard]] VimMotionLanding landing_of(const VimEditorView &view, const VimState &state,
                                          VimMotion motion);
[[nodiscard]] VimWantedColumn wanted_after(const VimWantedColumn &wanted, VirtualColumn landed,
                                           VimMotion motion);
[[nodiscard]] VimWantedColumn wanted_for(const VimEditorView &view, const VimState &state,
                                         VimMotion motion);
[[nodiscard]] VimStep cancelled(const VimState &state);
[[nodiscard]] VimStep failed(VimStep step, VimRepeatFailure failure);
// `ga` と `Ctrl-G` の 1 行の知らせの効果（#2193 の段 2・VimStepOperators.cpp）。
[[nodiscard]] VimStep viewed(VimStep step, VimAction action);
[[nodiscard]] VimStep language_queried(const VimState &state, LanguageQueryKind kind,
                                       VimStep unbound);
[[nodiscard]] VimStep diagnostic_commanded(const VimState &state, DiagnosticCommand command,
                                           VimStep unbound);
// `Z` の後ろの 1 鍵（#2190・VimStepMotions.cpp）。
[[nodiscard]] VimStep zet_step(const VimState &state, const VimKey &key);
// `Ctrl-w c`（#2535・VimStepMotions.cpp）。
[[nodiscard]] VimStep window_closed(const VimState &state);
[[nodiscard]] VimStep moved_or_failed(VimStep step, VimMotion motion, Offset from,
                                      const VimMotionLanding &landing);
[[nodiscard]] VimStep context_marked(VimStep step, const VimEditorView &view);
[[nodiscard]] VimStep jumped_by(VimStep step, const VimEditorView &view, VimMotion motion);
[[nodiscard]] VimStep landed_step(const VimState &state, const VimEditorView &view,
                                  VimMotion motion);
[[nodiscard]] VimStep motion_step(const VimState &state, const VimEditorView &view,
                                  VimMotion motion);
[[nodiscard]] VimStep jump_list_action(const VimState &state, const VimEditorView &view,
                                       VimAction action);
// `&` と `g&`（ADR 0168 の決定 1・VimStepSubstitute.cpp）。どちらも vim_substituted の 1 本へ流す。
[[nodiscard]] VimStep substitute_action(const VimState &state, const VimEditorView &view,
                                        VimAction action);
// `:s` の置き換えた後の着地（最後に置き換えた行の最初の非空白・end_column なら行末）と、置き換えの
// 数の報せ（3 つ以上のときだけ）。`c` の `a` も同じ規則（VimStepSubstitute.cpp・ADR 0168 の
// 追補 8・10）。
[[nodiscard]] Offset substitute_landing(const TextBuffer &text, const SubstituteResult &result,
                                        bool end_column);
[[nodiscard]] std::optional<VimSearchNotice> substitute_notice(const SubstituteResult &result);
// `c` の問いの始まり（ADR 0168 の決定 6・VimStepSubstituteConfirm.cpp）。matches の最初の当たりへ
// キャレットを置いて問い、`''` に置換の前のキャレットを置く。再生の中では問わずに断る。
[[nodiscard]] VimStep confirm_started(VimState next, const VimEditorView &view,
                                      std::vector<SubstituteMatch> matches,
                                      SubstituteConfirmation seed);
// Ex の行を書き換える命令（`:s` の族・`:d` `:y`・`:g`・ADR 0168）が共用する部品
// （VimStepSubstitute.cpp）。範囲を解いた最初と最後の行（両端を含む・1 始まり）。
using ExLineSpan = std::pair<std::size_t, std::size_t>;
// 報せと失敗だけの 1 歩（状態は ex_rested）。
[[nodiscard]] VimStep ex_noticed(const VimState &state, VimSearchNotice notice,
                                 VimRepeatFailure failure);
// 選択だけを selection に替えた view。選択は借用の欄なので、selection は返した view
// より長く生きる。
[[nodiscard]] VimEditorView view_selecting(const VimEditorView &view, const Selection &selection);
// 範囲を番地の種類（walk.kind）で歩いて、番地ごとの行と、直前の検索・カーソルの変化を値で
// 返す（ADR 0168 の追補・#2084 #2343・VimStepExLocation.cpp）。状態は書かない。
[[nodiscard]] VimExLocation ex_range_located(const VimState &state, const VimEditorView &view,
                                             const ExRangeWalk &walk);
// 歩いた答えの検索を書いた状態。
[[nodiscard]] VimState ex_location_remembered(const VimState &state, const VimExLocation &located);
// 歩いた後のカーソル（`;` が動かしていなければ view のキャレット）。
[[nodiscard]] Offset ex_location_caret(const VimEditorView &view, const VimExLocation &located);
// 命令の 1 歩に、歩いた答えの残り（履歴に足すパターン・折り返しの報せ・`;` のカーソル）を添える。
[[nodiscard]] VimStep ex_location_noted(VimStep step, const VimEditorView &view,
                                        const VimExLocation &located);
// 検索か `;` を含む番地へのオペレータ（`d:/pat/`）。範囲を歩いてから vim_command_operated へ流す。
[[nodiscard]] VimStep ex_located_operation(const VimState &state, const VimEditorView &view,
                                           const VimCommandMotion &motion, const ExRange &range);
// 範囲を歩いてから、解いた範囲と `;` の後のカーソルで命令 run(状態, view, 範囲) を流す 1 本。歩く
// 途中の失敗は命令を流さずに報せる。歩く番地の無い範囲（ex_range_walks が偽）は、状態を変えずに
// 行の番号へ替わるだけ。
template <typename Run>
[[nodiscard]] VimStep ex_located_step(const VimState &state, const VimEditorView &view,
                                      const ExRangeWalk &walk, const Run &run)
{
    const VimExLocation located = ex_range_located(state, view, walk);
    const VimState next = ex_location_remembered(state, located);
    if (located.failure.has_value())
    {
        return ex_location_noted(
            ex_noticed(next, located.failure.value(), VimRepeatFailure::refused), view, located);
    }
    const Selection moved = located.cursor.has_value()
                                ? collapsed_at(ex_location_caret(view, located))
                                : view.selection;
    return ex_location_noted(run(next, view_selecting(view, moved), located.range), view, located);
}
// 番地が行の命令（`:go` のほか全部）。
template <typename Run>
[[nodiscard]] VimStep ex_located_step(const VimState &state, const VimEditorView &view,
                                      const ExRange &range, const Run &run)
{
    return ex_located_step(state, view, ExRangeWalk{range, ExAddressKind::lines}, run);
}
// 範囲を行に解く 1 本（Vim の do_one_cmd の後半）。範囲が無ければキャレットの行。逆向きは E493、
// 本文の外は E16、マークが無ければ E20。
[[nodiscard]] std::expected<ExLineSpan, VimSearchNoticeKind>
ex_lines_resolved(const VimEditorView &view, const std::optional<ExRange> &range);
// 0 行目を 1 行目へ寄せない範囲（`:pu` の EX_ZEROR と `:m` `:t` の行き先・#2193）。ほかの規則は
// ex_lines_resolved と同じ。
[[nodiscard]] std::expected<ExLineSpan, VimSearchNoticeKind>
ex_lines_resolved_from_zero(const VimEditorView &view, const std::optional<ExRange> &range);
// 範囲だけの行（`:+2` `:'a` `:1,3`）の行き先の行（1 始まり・Vim の ex_range_without_command・
// #2048）。最後の番地の行で、本文の行数を超えたら最後の行・0 は 1 行目。最後の番地が負なら E16、
// マークが無ければ E20。逆向きは問わない。
[[nodiscard]] std::expected<std::size_t, VimSearchNoticeKind>
ex_line_resolved(const VimEditorView &view, const ExRange &range);
// 行でない数の番地（`:go` の ADDR_OTHER・#2320）。最後の番地の数を本文の行数で止めずに返す。負は
// E16、逆向きは E493。マークと検索は歩きが先に断る（ExAddressKind::numbers）。
[[nodiscard]] std::expected<std::size_t, VimSearchNoticeKind>
ex_count_resolved(const VimEditorView &view, const ExRange &range);
// Ex の命令の後の状態（鍵を食べ終えた NORMAL・`.`
// の直前の変更は保つ・オペレータ待ちならそのまま）。
[[nodiscard]] VimState ex_rested(const VimState &state);
// 行の中の最初の非空白の桁（Vim の beginline(BL_WHITE | BL_FIX)・空白だけなら最後の文字）。
[[nodiscard]] std::size_t ex_landing_column(std::string_view line);
// 打ったパターンを前向きの検索の形に（区切り delimiter の `\?` は `?` の文字・`/` は逃がす）。
[[nodiscard]] std::string ex_forward_pattern(std::string_view pattern, char delimiter);
// 前向きの形のパターンを、direction の区切りで覚える形に（`?` の検索は `?` を逃がす）。
[[nodiscard]] std::string ex_pattern_toward(std::string_view pattern, VimSearchDirection direction);
// 覚えた検索のパターンの前向きの形（`?` の検索の `\?` は `?` の文字・`/` は逃がす）。
[[nodiscard]] std::string ex_forward_search(const VimSearchSnapshot &search);
// 打った `?` のパターンの `\?` を `?` にした字（Vim が検索の履歴に置く形・#2084）。
[[nodiscard]] std::string ex_question_plain(std::string_view pattern);
// 番地 1 つの基点の行（Vim の get_address）。cursor は基点を省いた番地と `.` の行。マークが無ければ
// E20。
[[nodiscard]] std::expected<std::int64_t, VimSearchNoticeKind>
ex_address_base(const VimEditorView &view, const ExAddress &address, std::size_t cursor);
// 直前の検索のパターンの前向きの形（無ければ値なし）。
[[nodiscard]] std::optional<std::string> ex_last_search(const VimState &state);
// `:g` のパターンを直前の検索と置換のパターン（Vim の RE_BOTH・前の置換がある時だけ）に覚えた状態。
[[nodiscard]] VimState ex_pattern_remembered(VimState next, const VimEditorView &view,
                                             std::string_view pattern);
// `:g/{pat}/s//{rep}/` の置換（ADR 0168 の段 3a）。marked は `:g`
// が選んだ行（上から・空でない）で、 置換の本体を集合の行に 1
// 回だけ流す。当たりが無ければ失敗にせず、最後の選んだ行の頭に着く。
[[nodiscard]] VimStep global_substituted(const VimState &state, const VimEditorView &view,
                                         const ExSubstituteRequest &request,
                                         std::span<const std::size_t> marked);
// 行を動かす・写す・つなぐ・ずらす・貼る Ex（`:m` `:t` `:j` `:>` `:<` `:pu`・#2193 の段 1・
// VimStepExLineMoves.cpp）。ex_lines_rearranged は範囲つきの 1 命令、global_lines_rearranged は
// `:g` が選んだ行（上から・空でない）に流す 1 回（`:m` `:t` の行き先は `0` `$` `.`・`:pu`
// は無い）。
[[nodiscard]] VimStep ex_lines_rearranged(const VimState &state, const VimEditorView &view,
                                          const ExLinesRequest &request);
[[nodiscard]] VimStep global_lines_rearranged(const VimState &state, const VimEditorView &view,
                                              const ExLinesRequest &request,
                                              std::span<const std::size_t> marked);
// `:[range]ret[ab][!]`（#2231・VimStepRetab.cpp）。範囲が無ければ本文の全体。
[[nodiscard]] VimStep ex_retabbed(const VimState &state, const VimEditorView &view,
                                  const ExLinesRequest &request);
// `:[range]sor[t]`（#2435・VimStepSort.cpp）。範囲が無ければ本文の全体。
[[nodiscard]] VimStep ex_sorted(const VimState &state, const VimEditorView &view,
                                const ExLinesRequest &request);
// `:[range]k{x}` `:ma {x}` は範囲の最後の行にマークを置き、`:g` の中は最後の当たった行に置く。
// `:go [count]` は本文の count 番目のバイトへ跳ぶ（#2320・VimStepExPlaces.cpp）。
[[nodiscard]] VimStep ex_line_marked(const VimState &state, const VimEditorView &view,
                                     const ExLinesRequest &request, ExLineSpan span);
[[nodiscard]] VimStep global_line_marked(const VimState &state, const VimEditorView &view,
                                         const ExLinesRequest &request,
                                         std::span<const std::size_t> marked);
[[nodiscard]] VimStep ex_byte_reached(const VimState &state, const VimEditorView &view,
                                      const ExLinesRequest &request);
// `:ce` `:le` `:ri` の範囲の行と `:g` の当たった行（#2320・VimStepAlign.cpp）。
[[nodiscard]] VimStep ex_aligned(const VimState &state, const VimEditorView &view,
                                 const ExLinesRequest &request, ExLineSpan span);
[[nodiscard]] VimStep global_aligned(const VimState &state, const VimEditorView &view,
                                     const ExLinesRequest &request,
                                     std::span<const std::size_t> marked);
// `:[line]r {file}` の行を入れる（#2320・VimStepExLineMoves.cpp）。body は読んだ本文を LF に
// 写したもの（最後の改行はあっても無くてもよい・空なら何もしない）。
[[nodiscard]] VimStep ex_lines_read(const VimState &state, const VimEditorView &view,
                                    const ExReadRequest &request, std::string_view body);
// キャレットのバイトの桁を別の行に置いた位置（Vim の check_cursor_col・行の最後の文字と文字の頭へ
// 寄せる）。
[[nodiscard]] Offset ex_kept_column(const TextBuffer &text, std::size_t line, Offset caret);
[[nodiscard]] VimMotionRange characters_between(Offset first, Offset second);
[[nodiscard]] std::optional<VimMotionRange> lines_below(const TextBuffer &text, LineNumber line,
                                                        std::size_t steps);
[[nodiscard]] Offset inclusive_end(const TextBuffer &text, Offset at);
[[nodiscard]] std::optional<VimMotionRange> to_line_end(const TextBuffer &text, Offset caret,
                                                        std::size_t count, VimMotion motion);
[[nodiscard]] std::optional<VimMotionRange>
motion_range(const VimEditorView &view, VimMotion motion, std::size_t count, VimOperator operation);
[[nodiscard]] VimMotionRange exclusive_range(const TextBuffer &text, const VimMotionRange &range);
[[nodiscard]] VimMotionRange adjusted_for_exclusive(const TextBuffer &text,
                                                    const VimMotionRange &range, VimMotion motion);
[[nodiscard]] bool keeps_the_line_break(const TextBuffer &text, const VimMotionRange &range,
                                        VimMotion motion, VimOperator operation);
[[nodiscard]] VimMotionRange column_one_yank(const TextBuffer &text, const VimMotionRange &range);
[[nodiscard]] VimMotionRange whole_lines_for_delete(const TextBuffer &text,
                                                    const VimMotionRange &range);
// 書き手の結果（ADR 0051 の決定 6・追補（#848）の決定 C）。first は命令が完了した状態、second は
// `"+` `"*` へ書いたときと、`:set clipboard=unnamed` でレジスタを選ばずに無名へ書いたときだけ持つ
// 「OS へ出す本文」。呼び出し元が second を VimStep.clipboard へ写す。
using WrittenRegisters = std::pair<VimState, std::optional<VimRegister>>;
[[nodiscard]] std::expected<WrittenRegisters, VimRepeatFailure>
registers_written(const VimState &state, const std::optional<VimRegister> &value,
                  VimOperator operation, VimNumberedRule rule);
// 削除と変更がレジスタへ渡す値。行が 1 つも無い本文の行単位と矩形は値なし（#1742・ADR 0050 の
// 追補）。
[[nodiscard]] std::optional<VimRegister> deleted_register(const VimEditorView &view,
                                                          std::optional<VimRegister> value);
[[nodiscard]] VimStep with_clipboard(VimStep step, std::optional<VimRegister> clipboard);
[[nodiscard]] VimStep refused_register(const VimState &state);
[[nodiscard]] VimStep restored_at(VimStep step, Offset restore);
// 編集を返さない形の印を 1 打鍵の結果に添える（ADR 0181 の決定 1・2）。状態と効果は変えない。
[[nodiscard]] VimStep change_noted(VimStep step, std::optional<VimChange> change);
// changed の印に Vim が changed_* に渡した位置を書く（追補 #1374）。矩形の効果のように置き換えの
// 始まりが Vim の位置と違う所だけが呼ぶ。印が無ければ changed を立てる。
[[nodiscard]] VimStep change_placed(VimStep step, TextPosition at);
// 範囲が空の `d` `c` の印（ADR 0181・Vim の op_delete / op_change）。範囲が空でなければ step の
// まま。inclusive な移動（行末・語のテキストオブジェクト）は range.empty_change が writes_empty。
[[nodiscard]] VimStep empty_removal_noted(VimStep step, const TextBuffer &text,
                                          const VimMotionRange &range, VimOperator operation);
// VISUAL の鍵が範囲を取る種類（Vim の v_visop・nv_subst・nv_Replace の読み替え・#1436）。
[[nodiscard]] VimMode visual_operated_mode(VimMode mode, VimAction action) noexcept;
// 文字単位・行単位の選択にオペレータを効かせる VISUAL の道。オペレータ待ちの `gn` `gN` が選んだ
// 当たりへ流す（#1617）。
[[nodiscard]] VimStep visual_operator_applied(const VimState &state, const VimEditorView &view,
                                              VimOperator operation);
// VISUAL をオペレータで抜けた歩に覚え直した仮想桁を置く（Vim の oap->start_vcol / end_vcol・
// #1436）。`action` は抜けた鍵の動作（種類の読み替えと矩形の `C` `D` の行末を決める）。
[[nodiscard]] VimStep visual_operation_noted(const VimState &state, const VimEditorView &view,
                                             VimAction action, VimStep step);
// 矩形の `C` `D` の行末の状態（Vim の v_visop の curswant = MAXCOL・#1361・#1436）。
[[nodiscard]] VimState block_line_end_state(const VimState &state, VimAction action);
// i a I A の入口（回数は Esc で繰り返す・VISUAL の文字単位と行単位の `I` `A` も通る・#1436）。
[[nodiscard]] VimStep entered_insert(const VimState &state, Offset caret);
[[nodiscard]] Offset visual_restore(const VimState &state, const TextBuffer &text,
                                    const Selection &selection);
[[nodiscard]] OffsetRange removed_lines_range(const TextBuffer &text, const VimMotionRange &range);
[[nodiscard]] VimStep removed_exactly(const VimState &state, const VimEditorView &view,
                                      const VimMotionRange &range);
// 行単位の `c` は autoindent なら 1 行目の字下げを残し（Vim の op_change の b_p_ai・#1086）、
// 'smartindent' の印を立てる（op_change の can_si = may_do_si()・#2194）。
[[nodiscard]] VimStep changed(const VimState &state, const VimEditorView &view,
                              const VimMotionRange &range);
[[nodiscard]] VimStep yanked(const VimState &state, const TextBuffer &text, Offset caret,
                             const VimMotionRange &range);
[[nodiscard]] std::string cased_text(std::string_view text, VimOperator operation);
[[nodiscard]] VimStep case_changed(const VimState &state, const TextBuffer &text,
                                   const VimMotionRange &range, VimOperator operation);
// 字下げを動かす向き（shift_right / shift_left）と回数。回数は VISUAL の回数で、NORMAL は 1
// （Vim の op_shift の amount）。
using ShiftBy = std::pair<VimOperator, std::size_t>;
// 動かした後の字下げの桁（Vim の shift_line・`>` `<` と INSERT の `Ctrl-t` `Ctrl-d` と
// 'smartindent' が共用する 1 本・#2194）。indent.shift_round なら丸め、noshiftround は
// shiftwidth × 回数だけ動かし、左は 0 で止まる。大きすぎる桁は値なし。
[[nodiscard]] std::optional<std::size_t> shifted_columns(std::size_t columns, ShiftBy shift,
                                                         const VimIndent &indent) noexcept;
[[nodiscard]] std::optional<std::string> shifted_line(std::string_view line, ShiftBy shift,
                                                      const VimIndent &indent, std::size_t limit);
[[nodiscard]] VimStep shifted(const VimState &state, const VimEditorView &view,
                              const VimMotionRange &range, ShiftBy shift);
// VISUAL と矩形の `>` が lines 行（または range の覆う行）の字下げを作り直す前に、文書が limit に
// 収まる見込みがあるか（#1341）。1 行に足すのは noexpandtab で多くとも
// shiftwidth × 回数 / tabstop + tabstop + 1 バイト、expandtab で shiftwidth × 回数 + 1 バイト。
// 元の Tab を空白に開く分（expandtab は `<` でも増える）と NORMAL の `>>` は、shifted が行ごとに
// 作る前に数える（#2088）。
[[nodiscard]] bool shift_fits(const VimEditorView &view, std::size_t lines, ShiftBy shift) noexcept;
[[nodiscard]] bool range_shift_fits(const VimEditorView &view, const VimMotionRange &range,
                                    ShiftBy shift) noexcept;
// `gc` が切り替える最初の行と最後の行（#1000・ADR 0165 の追補 A5）。
using CommentedLines = std::pair<LineNumber, LineNumber>;
// `gc` の行コメントの切り替え（VimStepComment.cpp）。記号は view.language の表から引き、無ければ
// refused で失敗する。付けるか外すかは comment_toggled の 1 本。restore は u の戻り先。
[[nodiscard]] VimStep commented(const VimState &state, const VimEditorView &view,
                                CommentedLines lines, Offset restore);
[[nodiscard]] VimStep joined(const VimState &state, const VimEditorView &view, bool inserts_space);
// つなぐ最初の行と最後の行（J と gJ・NORMAL は回数から・VISUAL は選択の行から・#1417）。
using JoinedLines = std::pair<LineNumber, LineNumber>;
// つないだ 1 行と、最後につないだ所（行の中のバイト）。
using JoinedText = std::pair<std::string, std::size_t>;
// つなぐ所の空白の決め方（#2367）。inserts_space が偽（`gJ` `:j!`）なら none、真なら 'joinspaces'
// （state.joinspaces）で sentence か word。'joinspaces' を読むのはこの 1 か所。
[[nodiscard]] VimJoinSpacing join_spacing(const VimState &state, bool inserts_space) noexcept;
[[nodiscard]] JoinedText joined_text(const TextBuffer &text, JoinedLines lines,
                                     VimJoinSpacing spacing);
[[nodiscard]] VimStep lines_joined(const VimState &state, const TextBuffer &text, JoinedLines lines,
                                   bool inserts_space);
[[nodiscard]] VimStep swapped_characters(const VimState &state, const VimEditorView &view);
[[nodiscard]] VimOperator operation_of(const VimState &state) noexcept;
// オペレータを範囲に効かせる 1 本。本文は view.text、行単位の `c` は view.autoindent を読む。
[[nodiscard]] VimStep performed(const VimState &state, const VimEditorView &view, Offset caret,
                                const VimMotionRange &range);
// 表示だけの `g` の鍵（#1617 のレビュー M1）。`8g8` は失敗し、NORMAL は何もせず、オペレータ待ちは
// キャレットの上の空の範囲に効かせる。VISUAL は呼び手が選択のまま残す。
[[nodiscard]] bool finds_illegal_byte(const VimState &state, VimAction action) noexcept;
[[nodiscard]] VimStep displayed(const VimState &state, const VimEditorView &view, VimAction action);
[[nodiscard]] Offset operator_start(Offset before, Offset landing) noexcept;
[[nodiscard]] VimState finished_input_wait(const VimState &state);
[[nodiscard]] VimStep completed_character_search(const VimState &state, const VimEditorView &view,
                                                 VimCharacterSearch search,
                                                 VimCharacterSearchInvocation invocation);
[[nodiscard]] VimStep started_character_search(const VimState &state, VimCharacterSearchKind kind);
[[nodiscard]] VimStep started_prefix(const VimState &state, VimPrefix prefix);
[[nodiscard]] VimStep text_object_action(const VimState &state, VimAction action);
[[nodiscard]] VimStep repeated_character_search(const VimState &state, const VimEditorView &view,
                                                VimAction action);
[[nodiscard]] VimStep operated(const VimState &state, const VimEditorView &view, VimMotion motion);
[[nodiscard]] VimStep pending_operator(const VimState &state, VimOperator operation);
[[nodiscard]] VimStep operated_on_lines(const VimState &state, const VimEditorView &view,
                                        VimOperator operation);
[[nodiscard]] VimStep operated_to_line_end(const VimState &state, const VimEditorView &view,
                                           VimOperator operation);
// 回数で本文を増やす編集（`p` `P` の回数・INSERT の回数の反復・`o` の回数・矩形の `p`・矩形の
// `I` `A` `c` `C` の写し・VISUAL と矩形の `>`）が、編集の後も文書の上限 limit（製品は
// maximum_document_bytes・ADR 0159 の決定 7・VimEditorView.document_limit）に収まる残りの
// バイト数と、piece を count 個並べた量が room に収まるか（#1341）。確保の前に掛け算をせずに
// 判定する。
[[nodiscard]] std::size_t count_room(const TextBuffer &text, std::size_t limit) noexcept;
[[nodiscard]] bool fits_repeated(std::size_t piece, std::size_t count, std::size_t room) noexcept;
// LF で数えた効果の本文を文書へ写した後のバイト数。controller が `\n` を文書の改行の形へ直すので、
// CRLF の文書では改行 1 つが 2 バイトになる（#1341）。
[[nodiscard]] std::size_t written_bytes(std::string_view body, const TextBuffer &text) noexcept;
// body を count 個並べた本文。文書へ写した後に limit を超えるなら確保せずに too_large。
[[nodiscard]] std::expected<std::string, VimRepeatFailure>
repeated(std::string_view body, std::size_t count, const TextBuffer &text, std::size_t limit);
[[nodiscard]] std::size_t last_code_point_size(std::string_view body);
[[nodiscard]] VimInsertAt put_characters(const TextBuffer &text, Offset caret, std::string body,
                                         VimPutSide side);
[[nodiscard]] VimInsertAt put_lines(const TextBuffer &text, Offset caret, std::string body,
                                    VimPutSide side);
[[nodiscard]] std::optional<VimRegisterSelection> register_selection_of(char32_t name);
[[nodiscard]] VimStep selected_register(const VimState &state, const VimKey &key);
[[nodiscard]] VimBlockRange block_of(const VimState &state, const VimEditorView &view);
// 矩形の左上（Vim の oap->start・取る・消す・置き換える・`:` の後のキャレット）。
[[nodiscard]] Offset block_caret(const VimBlockRange &block);
[[nodiscard]] VimStep block_operated(const VimState &state, const VimEditorView &view,
                                     VimOperator operation);
// 矩形の `D`。選んだ矩形を `$` で取り直して消す（`C` と同じ取り直し・#1417）。
[[nodiscard]] VimStep block_removed_to_line_end(const VimState &state, const VimEditorView &view);
[[nodiscard]] VimStep replaced_block(const VimState &state, const VimEditorView &view,
                                     char32_t target);
[[nodiscard]] VimStep cased_block(const VimState &state, const VimEditorView &view,
                                  VimOperator operation);
// 矩形の `I` `A`（入口）と `c` `C`（消してから入る）と、Esc で 1 行目の本文を写す 1 行の形と、
// 矩形の `>` `<`（ADR 0035 の追補 #1042）。
[[nodiscard]] VimStep block_inserted(const VimState &state, const VimEditorView &view,
                                     VimAction action);
[[nodiscard]] VimStep block_changed(const VimState &state, const VimEditorView &view,
                                    VimColumnWish wish);
[[nodiscard]] std::optional<VimBlockEdit> block_insert_edit(const TextBuffer &text, LineNumber line,
                                                            const VimBlockInsert &insert,
                                                            std::string_view body);
[[nodiscard]] std::string block_copied_body(const VimBlockInsert &insert, std::string body,
                                            TabStop stop);
[[nodiscard]] VimBlockInsert block_insert_moved(const VimBlockInsert &insert,
                                                const VimEditorView &view, const VimKey &key,
                                                bool stopped);
[[nodiscard]] VimStep shifted_block(const VimState &state, const VimEditorView &view,
                                    ShiftBy shift);
// 矩形レジスタの行（本文は LF で区切られ、末尾に改行は無い・VimStepBlock.cpp）。矩形の `p` と
// Ex の `:pu`（#2193）が読む。
[[nodiscard]] std::vector<std::string> block_register_lines(std::string_view body);
// 選んだレジスタの本文（ADR 0050・読みの 1 本）。file_name は `"%`
// の本文（VimEditorView.file_name）。
[[nodiscard]] VimRegister register_read(const VimState &state, std::string_view file_name,
                                        const std::optional<VimRegisterSelection> &chosen);
// 読むだけのレジスタ（`":` `".` `"/` `"%`）か。書く命令は registers_written が断る（#769）。
[[nodiscard]] bool reads_only(VimRegisterTarget target) noexcept;
[[nodiscard]] bool refuses_put(const VimState &state, const VimRegister &source);
// `".p` `".P`（NORMAL と VISUAL・#769）。`".` を選んでいなければ値なし。Vim の do_put は `".` を
// 貼らず、`a`（`p`）か `i`（`P`）と挿入の本文を回数ぶんと Esc
// を先読みへ積む（stuff_inserted）ので、 同じ鍵の列を VimReplay で流す。VISUAL は先に選択を
// `d`（`P` は `"_d`）で消す鍵を頭に置く。
[[nodiscard]] std::optional<VimStep> inserted_put(const VimState &state, const VimEditorView &view,
                                                  VimPutSide side);
[[nodiscard]] VimStep put_step(const VimState &state, const VimEditorView &view, VimPutSide side);
// VISUAL の `p` `P`（#1418・矩形は #1461・Vim の nv_put_opt）。
// 選択を消してからレジスタの本文で置き換える。
[[nodiscard]] VimStep visual_put(const VimState &state, const VimEditorView &view, VimPutSide side);
[[nodiscard]] VimStep started_replacement(const VimState &state);
[[nodiscard]] VimStep replacement_key(const VimState &state, const VimEditorView &view, VimKey key);
[[nodiscard]] VimMode rested_mode(VimMode mode);
// 直前の検索を書く 1 本と、打ったパターンの検索の値（空は直前の使い直し・無ければ値なし）。
// 検索の鍵と `:s` `:g` と Ex の番地（#2084）が共用する（VimStepSearch.cpp）。
[[nodiscard]] VimState search_remembered(VimState state, VimSearchSnapshot search);
[[nodiscard]] std::optional<VimSearchSnapshot>
typed_search(const std::optional<VimSearchSnapshot> &last, std::string_view pattern,
             VimSearchDirection direction, VimPatternCase letter_case);
// 同じパターン・足し・smartcase の扱いのまま、向きだけを替えた検索（字の区切りを逃がし直す）。
[[nodiscard]] VimSearchSnapshot turned_search(const VimSearchSnapshot &search,
                                              VimSearchDirection direction,
                                              VimPatternCase letter_case);
[[nodiscard]] VimStep searched_key(const VimState &original, const VimEditorView &view,
                                   const VimSearchPattern &key);
[[nodiscard]] VimStep search_action(const VimState &state, const VimEditorView &view,
                                    VimAction action);
[[nodiscard]] VimState visual_resting(const VimState &state, VimMode mode);
[[nodiscard]] VimLastVisual visual_left(const VimState &state, const VimEditorView &view);
[[nodiscard]] std::optional<VimStep> reselected_visual(const VimState &state,
                                                       const VimEditorView &view);
[[nodiscard]] VimStep visual_acted(const VimState &state, const VimEditorView &input,
                                   VimAction action);
[[nodiscard]] VimStep visual_character(const VimState &state, const VimEditorView &view,
                                       VimCharacter key);
// 数の増減（VimStepNumbers.cpp・ADR 0015 の決定 14）。
[[nodiscard]] VimStep numbered(const VimState &state, const VimEditorView &view, VimAction action);
[[nodiscard]] VimStep visual_numbered(const VimState &state, const VimEditorView &view,
                                      VimAction action);
[[nodiscard]] VimStep visual_special(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey key);
[[nodiscard]] VimStep insert_special(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey key);
[[nodiscard]] VimStep insert_character(const VimState &state, const VimEditorView &view,
                                       VimCharacter key);
// autoindent の字下げ（VimStepInsert.cpp・#1086）。[from, limit) の頭の空白と Tab のバイト数。
[[nodiscard]] std::size_t leading_blank_bytes(const TextBuffer &text, Offset from, Offset limit);
// [floor, caret) の終わりの空白と Tab のバイト数（#1086・Vim の truncate_spaces と stop_insert の
// 後ろ向きの歩き）。キャレットの手前の窓だけを読む。
[[nodiscard]] std::size_t trailing_blank_bytes(const TextBuffer &text, Offset floor, Offset caret);
// INSERT の字下げ（VimStepIndent.cpp・#2194 の段 1）。
// - opens_indented: 改行と `o` `O` が新しい行に字下げを写すか（'autoindent' か 'smartindent'）。
// - opened_indent: 新しい行の字下げと印（Vim の open_line）。開く行はキャレットの行。splits は
//   INSERT の改行でキャレットで割るか（`o` `O` は偽）、below は下へ開くか。桁は頭の空白と Tab を
//   indent_cells の 1 本で数え（ADR 0193 の決定 7）、作り直しは `>` `<` と同じ vim_indent_text
//   （ADR 0196 の決定 4）。
// - opened_marks: 新しい行に入るときの印（Vim の can_si = may_do_si()）。open_line と行単位の
//   `c`（op_change）の 2 つの入口が呼ぶ 1 本。
// - smart_indented_character: 打った `{` `}` `#` が字下げを直した置き換え（Vim の ins_try_si・
//   直さないなら空）。
// - insert_shifted: `Ctrl-t` `Ctrl-d`（`0 Ctrl-d` `^ Ctrl-d` を含む・Vim の ins_shift）。
// どれも回数の鍵の列には足さない（呼び手の insert_recorded）。
using OpenedIndent = std::pair<std::string, VimIndentMarks>;
[[nodiscard]] bool opens_indented(const VimEditorView &view) noexcept;
[[nodiscard]] VimIndentMarks opened_marks(const VimEditorView &view) noexcept;
[[nodiscard]] OpenedIndent opened_indent(const VimState &state, const VimEditorView &view,
                                         bool splits, bool below);
[[nodiscard]] std::optional<VimStep>
smart_indented_character(const VimState &state, const VimEditorView &view, VimCharacter key);
[[nodiscard]] VimStep insert_shifted(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey key);
// 'softtabstop' と 'expandtab' の INSERT の鍵（VimStepSoftTab.cpp・#1991 の段 B・ADR 0196 の
// 2026-12-10 の追補）。
// - soft_tab_inserted: `<Tab>` が空白で埋める置き換え（Vim の ins_tab）。Tab の 1 文字のままなら
//   空。埋める空白が文書の上限に収まらなければ何もしない。
// - soft_tab_erased: `<BS>` が 'softtabstop' の止まりまで消す置き換え（Vim の ins_bs の
//   softtabstop の枝）。今までの 1 文字消しなら空。印 typed_space を消した状態を返す（`<BS>` は
//   typed_space_noted が印を保つ鍵なので）。
// どちらも回数の鍵の列には足さない（呼び手が足す）。
[[nodiscard]] std::optional<VimStep> soft_tab_inserted(const VimState &state,
                                                       const VimEditorView &view);
[[nodiscard]] std::optional<VimStep> soft_tab_erased(const VimState &state,
                                                     const VimEditorView &view);
// 字下げを写した印（VimState.auto_indented）を鍵の後に保つか消す 1 か所（#1086）。
[[nodiscard]] VimStep auto_indent_noted(const VimState &before, const TextBuffer &text,
                                        VimStep step, const VimKey &key);
// 印が立ったまま INSERT を `Ctrl-o` で離れる（Vim の stop_insert の did_ai・#1086）。字下げだけの
// 行なら字下げを消した効果、消すものが無ければ空。
[[nodiscard]] std::optional<VimStep> auto_indent_paused(const VimState &state,
                                                        const VimEditorView &view, VimStep step);
// INSERT の `Ctrl-g {鍵}`（#2193 の段 2・VimStepInsert.cpp）。
[[nodiscard]] VimStep insert_control_g_step(const VimState &state, const VimEditorView &view,
                                            const VimKey &key);
// `<C-g>U` の印（VimState.arrow_keeps_insert・#2128 の段 1）。arrow_kept は鍵が印の後の同じ行の
// 中の `<Left>` `<Right>` か、kept_move は効果がその移動か、arrow_keep_settled は鍵の後に印を
// 消す 1 か所（その鍵が立てた印だけを残す・vim_step と回数の流し直しが通す）。
[[nodiscard]] bool arrow_kept(const VimState &state, const VimEditorView &view, const VimKey &key);
[[nodiscard]] bool kept_move(const VimEffect &effect) noexcept;
[[nodiscard]] VimStep arrow_keep_settled(const VimState &before, VimStep step);
[[nodiscard]] VimStep insert_register_step(const VimState &state, const VimEditorView &view,
                                           const VimKey &key);
// INSERT の補完（VimStepCompletion.cpp・#1845・ADR 0169 の決定 3）。completion_ends は開いている
// 補完を確定する鍵（補完の鍵 Ctrl-n Ctrl-p Ctrl-e Ctrl-y でない鍵）か。completion_settled は補完を
// 閉じ、選んでいた語を打った鍵（completion_typed_keys・元の接頭辞と違う分の Backspace と語の残りの
// 文字）として `.` の記録と回数の鍵の列に足した状態（Vim の ins_compl_fixRedoBufForLeader）。
// vim_step が鍵を流す前に通す 1 か所。completion_stepped は Ctrl-n / Ctrl-p（閉じていれば候補の
// 写しから始める）、completion_cancelled は Ctrl-e、completion_accepted は Ctrl-y（どちらも閉じて
// いれば何もしない）。completion_recording は補完の鍵の後の `.` の記録（補完の鍵は記録に残さない・
// 補完の鍵でなければ空）。
[[nodiscard]] bool completion_ends(const VimState &state, const VimKey &key) noexcept;
[[nodiscard]] std::vector<VimKey> completion_typed_keys(const VimInsertCompletion &completion);
[[nodiscard]] VimState completion_settled(const VimState &state);
[[nodiscard]] VimStep completion_stepped(const VimState &state, const VimEditorView &view,
                                         CompletionDirection direction);
[[nodiscard]] VimStep completion_cancelled(const VimState &state, const VimEditorView &view);
[[nodiscard]] VimStep completion_accepted(const VimState &state);
// INSERT の補完の鍵の入口（insert_special が Ctrl-n Ctrl-p Ctrl-e Ctrl-y を渡す）。
[[nodiscard]] VimStep completion_keyed(const VimState &state, const VimEditorView &view,
                                       VimSpecialKey key);
[[nodiscard]] std::optional<VimRepeatRecord>
completion_recording(const VimState &before, const VimRepeatRecord &record, const VimKey &key);
// 変更の印を立てる 1 か所（VimStepChange.cpp・ADR 0181 の決定 2）。本文を置き換える効果を返す step
// に changed の印を立て、位置が無ければ効果の既定の位置を書く。
[[nodiscard]] VimStep change_marked(const VimEditorView &view, VimStep step);
[[nodiscard]] bool restarts_insert(VimKey key) noexcept;
[[nodiscard]] bool erased_nothing(const VimKey &key, const VimEffect &effect) noexcept;
[[nodiscard]] bool moved_nothing(const VimKey &key, const VimEffect &effect) noexcept;
[[nodiscard]] VimState insert_started(const VimState &state, const VimEditorView &view,
                                      const VimKey &key);
[[nodiscard]] VimStep insert_start_kept(const VimState &before, VimStep step, const VimKey &key);
[[nodiscard]] VimStep completed_text_object(const VimState &state, const VimEditorView &view,
                                            const VimTextObjectSpan &span);
[[nodiscard]] VimStep completed_text_object(const VimState &state, const VimEditorView &view,
                                            const VimTextObjectCancel &cancel);
[[nodiscard]] std::optional<char32_t> macro_name_of(const VimKey &key) noexcept;
[[nodiscard]] VimStep started_macro(const VimState &state, const VimKey &key);
[[nodiscard]] VimRegister appended_recording(const VimRegister &old, std::string_view text);
[[nodiscard]] VimStep macro_record_action(const VimState &state, const VimEditorView &view);
[[nodiscard]] VimStep replayed_macro(const VimState &state, const VimKey &key);
[[nodiscard]] VimStep repeated_change(const VimState &state);
[[nodiscard]] VimStep vim_recorded(const VimState &before, const VimEditorView &view, VimStep step,
                                   VimKey key);
// オペレータ待ちの `:` の確定の記録（#1549）。typed の文字と `<CR>` を `:` までの記録に足す。
[[nodiscard]] VimStep command_motion_recorded(const VimState &before, const VimEditorView &view,
                                              VimStep step, std::string_view typed);
[[nodiscard]] VimStep macro_recorded(const VimState &before, const VimEditorView &view,
                                     VimStep step, VimKey key);
inline constexpr std::size_t single_step = 1;
inline constexpr std::size_t decimal_base = 10;
inline constexpr char32_t line_feed = U'\n';
// `Ctrl-g`（BEL）。INSERT では前置き（#2193 の段 2）。
inline constexpr char32_t control_g_code = U'\x07';
inline constexpr char32_t carriage_return_character = 0x0D;
[[nodiscard]] std::size_t count_of(const std::optional<VimCount> &count) noexcept;
[[nodiscard]] std::optional<VimCount> combined_count(const VimState &state) noexcept;
[[nodiscard]] std::size_t resolved_count(const VimState &state) noexcept;
[[nodiscard]] std::size_t resolved_motion_count(const VimState &state, const TextBuffer &text,
                                                VimMotion motion) noexcept;
[[nodiscard]] LineNumber line_of(const TextBuffer &text, Offset caret);
[[nodiscard]] Offset forward_characters(const TextBuffer &text, Offset caret, std::size_t count);
[[nodiscard]] Offset backward_characters(const TextBuffer &text, Offset caret, std::size_t count);
[[nodiscard]] VimWantedColumn wanted_column_of(const TextBuffer &text, const VimState &state,
                                               Offset caret);
[[nodiscard]] VirtualColumn landed_column(const TextBuffer &text, VimMode mode, Offset anchor,
                                          Offset moved);
[[nodiscard]] Offset rested_in(const TextBuffer &text, Offset caret, VimMode mode);
[[nodiscard]] Offset caret_on_line(const TextBuffer &text, const VimWantedColumn &wanted,
                                   LineNumber line, VimMode mode);
[[nodiscard]] LineNumber line_below(const TextBuffer &text, LineNumber line, std::size_t count);
[[nodiscard]] LineNumber line_above(LineNumber line, std::size_t count);
// INSERT の `Ctrl-o`（ADR 0182・VimStepRestart.cpp）。
[[nodiscard]] bool pauses_insert(const VimState &state, const VimKey &key) noexcept;
[[nodiscard]] VimStep insert_paused(const VimState &state, const VimEditorView &view);
[[nodiscard]] VimStep insert_restart_noted(const VimState &before, const VimEditorView &view,
                                           VimStep step, const VimKey &key);
[[nodiscard]] const std::optional<VimRepeatRecord> &repeated_record(const VimState &state) noexcept;
[[nodiscard]] bool restarted_untyped(const VimState &state) noexcept;
} // namespace nenenib::core::detail
