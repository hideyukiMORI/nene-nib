#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"

#include "CommandEdit.hpp"
#include "DisplayText.hpp"
#include "DocumentCaret.hpp"
#include "Edit.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "ExLineRequest.hpp"
#include "ExResult.hpp"
#include "FeatureCosts.hpp"
#include "FindState.hpp"
#include "FormattedSpan.hpp"
#include "FormattingPieces.hpp"
#include "HistoryDirection.hpp"
#include "InputLinePrompt.hpp"
#include "KeyMap.hpp"
#include "KeyMapEmit.hpp"
#include "KeyMapPass.hpp"
#include "KeyMapPending.hpp"
#include "LineNumber.hpp"
#include "MapTimeout.hpp"
#include "MapTimer.hpp"
#include "PaneResizeStep.hpp"
#include "PaneSizing.hpp"
#include "PiecesTop.hpp"
#include "PointerReach.hpp"
#include "QuantityText.hpp"
#include "ReplayLevel.hpp"
#include "ScopedValue.hpp"
#include "ScrollFollow.hpp"
#include "SearchLine.hpp"
#include "SearchPreview.hpp"
#include "Selection.hpp"
#include "SplitLayout.hpp"
#include "TabRecency.hpp"
#include "TabStep.hpp"
#include "TextBuffer.hpp"
#include "TextCaret.hpp"
#include "TextPosition.hpp"
#include "UiMessage.hpp"
#include "Utf8.hpp"
#include "VimBlockEdit.hpp"
#include "VimCaret.hpp"
#include "VimCharacter.hpp"
#include "VimClipboardText.hpp"
#include "VimDocumentCommand.hpp"
#include "VimInsertBlock.hpp"
#include "VimJumpLists.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimKeySource.hpp"
#include "VimMapMode.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarkPosition.hpp"
#include "VimMatchRequest.hpp"
#include "VimMode.hpp"
#include "VimNavigate.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRemoveBlock.hpp"
#include "VimReplaceBlock.hpp"
#include "VimReplay.hpp"
#include "VimReplayKind.hpp"
#include "VimRoundTrip.hpp"
#include "VimSearch.hpp"
#include "VimSearchCommand.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchNotice.hpp"
#include "VimSearchPattern.hpp"
#include "VimSpecialKey.hpp"
#include "VimStep.hpp"
#include "VimStepSource.hpp"
#include "VimSwitchTab.hpp"
#include "VimTabs.hpp"
#include "VimTypedRequest.hpp"
#include "VimTypedSearch.hpp"
#include "VimVisualReselect.hpp"
#include "VimWindowCommand.hpp"
#include "VisualPosition.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
using detail::measured;
using detail::previewed_line;
using detail::searched_text;
using detail::typed_pattern;
using detail::with_document_newlines;

namespace
{
// :normal! の口が、開いた INSERT を終えるために流す Esc の上限（#2488）。要るのは多くて 3 つ:
// `Ctrl-r` の名前の待ちを消す・`<C-o>c` の INSERT を抜けて始め直す・始め直した INSERT を抜ける。
// Esc が状態を変えずに断られ続けても止まるように数で切る。
constexpr std::size_t closing_escape_limit = 3;

// 1 鍵の失敗（Issue #983）。鍵が自分で失敗しなければ、その鍵が返した再生（`.` `@`）を打ち切った
// 失敗を受け取って消す。Vim の :normal! は再生の中の失敗で `.` の後ろの鍵も捨てる（実測）。
[[nodiscard]] std::optional<core::VimRepeatFailure>
step_failure(std::optional<core::VimRepeatFailure> own,
             std::optional<core::VimRepeatFailure> &replayed) noexcept
{
    return own.has_value() ? own : std::exchange(replayed, std::nullopt);
}

// INSERT を抜けた位置を `'^` に置く（ADR 0152 の追補・#1039）。engine は効果を写した後の
// キャレットからの右への差で返すので、効果を写した後に置き、写した編集の行のずれは掛けない。
// 差が無い鍵（大半の鍵）では状態を写さない。
void place_insert_left(EditorState &state, std::optional<std::size_t> left)
{
    if (!left.has_value())
    {
        return;
    }
    core::VimMarks marks = state.vim_marks();
    marks.last_insert = core::vim_mark_position_of(
        state.text(), core::Offset{state.selection().caret.value + left.value()});
    state = state.with_vim_marks(std::move(marks));
}

// VISUAL の `p` `P` の後の前の選択を置く（ADR 0018 の追補 #1418）。engine は貼った本文の両端を
// 効果を写した後の位置で返すので、place_insert_left と同じく効果を写した後に置く。
void place_visual_after(EditorState &state, const std::optional<core::VimLastVisual> &visual)
{
    if (!visual.has_value())
    {
        return;
    }
    core::VimMarks marks = state.vim_marks();
    marks.last_visual = visual;
    state = state.with_vim_marks(std::move(marks));
}

// 効果を写した後の位置で engine が返すマーク（`'^` と VISUAL の `p` `P` の後の前の選択）を置く。
void placed_after_effect(EditorState &state, const core::VimStep &step)
{
    place_insert_left(state, step.insert_left);
    place_visual_after(state, step.visual_after);
}

// 確定の検索の鍵と同じ vim_find_match 1 本で探した当たりの位置（ADR 0041 の決定 1）。
// 不一致は当たり無しで、報せは出さない。
[[nodiscard]] std::optional<core::TextPosition> found_match(const core::TextBuffer &text,
                                                            const core::VimPattern &pattern,
                                                            const core::VimMatchRequest &request)
{
    const auto hit = core::vim_find_match(text, pattern, request);
    if (!hit)
    {
        return std::nullopt;
    }
    return hit.value().position;
}

// Ctrl-G / Ctrl-T の後の検索の起点（ADR 0043 の決定 3）。着いた当たりから入力行と反対の向きへ
// 回数ぶん戻った当たりで、そこから入力行の向きへ探すと着いた当たりに戻る。'nowrapscan' で手前に
// 当たりが無いとき（回数 1）は本文の端を起点にする: 手前に当たりが無いので、端から探しても着いた
// 当たりに着く（Vim の may_adjust_incsearch_highlighting は search_start を当たりの 1 文字手前へ
// 置くだけで、手前の当たりを探さない・ex_getln.c の読み・oracle は incsearch を測れない・#1622）。
[[nodiscard]] std::optional<core::TextPosition> hop_start(const core::TextBuffer &text,
                                                          const core::VimPattern &pattern,
                                                          const core::VimMatchRequest &request)
{
    const auto found = found_match(text, pattern, request);
    if (found.has_value() || request.wrapscan || request.count != 1)
    {
        return found;
    }
    const core::TextPosition edge = request.direction == core::VimSearchDirection::backward
                                        ? core::TextPosition{}
                                        : text.position_of(core::Offset{text.size_bytes()});
    if (edge == request.from)
    {
        return std::nullopt;
    }
    return edge;
}

// Ctrl-G / Ctrl-T が動かすパターン。`;` の連なりは起点から 1 つずつ流すので、当たりを動かす起点を
// 作れない（無し・#2469）。
[[nodiscard]] std::optional<core::VimPattern> hopped_pattern(const core::SearchLine &line,
                                                             const EditorState &state)
{
    return core::vim_search_command(line.text(), line.direction()).next.has_value()
               ? std::nullopt
               : typed_pattern(line, state);
}

// 入力中のパターンの次の当たり。検索の起点から入力行の向きへ、確定の鍵と同じ回数だけ探す
// （ADR 0041 の決定 3・ADR 0043 の決定 1）。解析の失敗と不一致は当たり無し。
[[nodiscard]] std::optional<core::TextPosition> previewed_match(const EditorState &state,
                                                                const SearchPreview &preview)
{
    const core::TextPosition from = preview.from;
    const core::SearchLine *line = previewed_line(state);
    if (line == nullptr)
    {
        return std::nullopt;
    }
    const auto text = searched_text(*line);
    if (!text.has_value())
    {
        return std::nullopt;
    }
    const std::size_t count = core::vim_search_count(state.vim());
    const core::TextBuffer &buffer = state.vim_text();
    // 閉じる区切りの後ろ（足しと `;` の連なり）があれば、確定と同じ 1 本で流す（#2469）。
    if (core::vim_search_command(text.value(), line->direction()).closed)
    {
        const auto at = core::vim_typed_match(
            buffer, state.vim().last_search,
            core::VimTypedRequest{text.value(), line->direction(),
                                  core::search_case(state.settings()), buffer.offset_of(from),
                                  count, state.vim().wrapscan, preview.placing});
        return at.has_value() ? std::optional{buffer.position_of(at.value())} : std::nullopt;
    }
    const auto pattern = typed_pattern(*line, state);
    if (!pattern.has_value())
    {
        return std::nullopt;
    }
    return found_match(buffer, pattern.value(),
                       core::VimMatchRequest{from, line->direction(), count, state.vim().wrapscan});
}

// 境界が文字の途中か CRLF の間なら、覆う範囲を外へ 1 バイト広げる向きに動かせるか。
[[nodiscard]] bool splits_a_character(std::string_view text, std::size_t at) noexcept
{
    if (at == 0 || at >= text.size())
    {
        return false;
    }
    const auto byte = static_cast<unsigned char>(text[at]);
    return (byte & 0xC0U) == 0x80U || (text[at] == '\n' && text[at - 1] == '\r');
}

// 先頭の共通部分の長さ。文字と CRLF を割らない所まで戻す。
[[nodiscard]] std::size_t common_head(std::string_view before, std::string_view after) noexcept
{
    std::size_t head = 0;
    const std::size_t shorter = std::min(before.size(), after.size());
    while (head < shorter && before[head] == after[head])
    {
        ++head;
    }
    while (head > 0 && (splits_a_character(before, head) || splits_a_character(after, head)))
    {
        --head;
    }
    return head;
}

// 末尾の共通部分の長さ（先頭の共通部分とは重ねない）。文字と CRLF を割らない所まで戻す。
[[nodiscard]] std::size_t common_tail(std::string_view before, std::string_view after,
                                      std::size_t head) noexcept
{
    std::size_t tail = 0;
    const std::size_t room = std::min(before.size(), after.size()) - head;
    while (tail < room && before[before.size() - 1 - tail] == after[after.size() - 1 - tail])
    {
        ++tail;
    }
    while (tail > 0 && (splits_a_character(before, before.size() - tail) ||
                        splits_a_character(after, after.size() - tail)))
    {
        --tail;
    }
    return tail;
}

// 前後の本文の違う所を覆う 1 つの Edit（ADR 0046 の決定 3）。同じ本文なら空。restore は畳む
// 単位の最初の編集の値を呼ぶ側が渡す（ADR 0052 の決定 3）。
[[nodiscard]] std::optional<core::Edit> covering_edit(std::string_view before,
                                                      std::string_view after, core::Offset restore)
{
    if (before == after)
    {
        return std::nullopt;
    }
    const std::size_t head = common_head(before, after);
    const std::size_t tail = common_tail(before, after, head);
    return core::Edit{core::Offset{head},
                      std::string(before.substr(head, before.size() - head - tail)),
                      std::string(after.substr(head, after.size() - head - tail)), restore};
}

// 回数で本文を増やす編集を文書の上限で断った鍵の知らせ（#1341・Vim 9.1 の同じ種類の文）。
constexpr std::string_view too_long_notice = "E1240: Resulting text too long";
// engine を呼ぶ 1 か所の写し（Issue #1023）。鍵は vim_step・`:N` の行は vim_line_jumped・押しの
// VISUAL は vim_pointer_selected（#1250）・オペレータ待ちの `:` の確定は
// vim_command_operated（#1549）・`:s` の族は vim_substituted（ADR 0168）・`:d` `:y` は
// vim_lines_edited・`:g` は vim_global（ADR 0168 の段 3a）。
[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view, const core::VimKey &key)
{
    return core::vim_step(state, view, key);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::ExLineRequest &request)
{
    return core::vim_line_jumped(state, view, request);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const PointerSelection &pointed)
{
    switch (pointed.reach)
    {
    case PointerReach::starts:
        return core::vim_pointer_selected(state, view, pointed.selection, pointed.mode);
    case PointerReach::extends:
        return core::vim_pointer_extended(state, view, pointed.selection, pointed.mode);
    }
    std::unreachable();
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const InsertRestartRequest &restart)
{
    return core::vim_restarted_insert(state, view, restart.command_caret);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::VimCommandMotion &motion)
{
    return core::vim_command_operated(state, view, motion);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::ExSubstituteRequest &request)
{
    return core::vim_substituted(state, view, request);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::SubstituteAnswer &answer)
{
    return core::vim_substitute_answered(state, view, answer);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::ExLinesRequest &request)
{
    return core::vim_lines_edited(state, view, request);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::ExGlobalRequest &request)
{
    return core::vim_global(state, view, request);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const CompletionChoice &choice)
{
    return core::vim_completion_chosen(state, view, choice.row);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const SnippetFieldClear &clear)
{
    return core::vim_snippet_field_cleared(state, view, clear.range);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view, const ReadLines &read)
{
    return core::vim_lines_read(state, view, read.request, read.body);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const core::ExRangeWalk &walk)
{
    return core::vim_range_walked(state, view, walk);
}

[[nodiscard]] core::VimStep engine_step(const core::VimState &state,
                                        const core::VimEditorView &view,
                                        const VimStepSource &source)
{
    return std::visit([&state, &view](const auto &chosen)
                      { return engine_step(state, view, chosen); }, source);
}

// engine が求めた行の画面行数を、行の順の列へ足す。同じ行を 2 度求めたら往復の契約の破れ
// （inconsistent・ADR 0133 の追補 2026-10-18）。
[[nodiscard]] std::expected<void, TextLayoutFailure>
measured_rows(std::vector<core::VimLineRows> &rows, core::LineNumber line, VisualTextView &text)
{
    const auto unasked = vim_rows_unasked(rows, line);
    if (!unasked)
    {
        return unasked;
    }
    const auto found = std::ranges::lower_bound(
        rows, line.value, {}, [](const core::VimLineRows &value) { return value.line.value; });
    const auto count = text.rows(line);
    if (!count)
    {
        return std::unexpected(count.error());
    }
    rows.insert(found, core::VimLineRows{line, count.value()});
    return {};
}

// engine が求めた行の中の画面行を、答えの列へ足す（ADR 0144 の決定 2）。同じ答えを 2 度足したら
// 答えが問いに当たっていない往復の契約の破れ（inconsistent）。row_span 自身の失敗はそのまま。
[[nodiscard]] std::expected<void, TextLayoutFailure>
measured_span(std::vector<core::VimRowSpan> &spans, const core::VimRowRequest &request,
              VisualTextView &text)
{
    const auto span = text.row_span(request);
    if (!span)
    {
        return std::unexpected(span.error());
    }
    const auto unanswered = vim_span_unanswered(spans, span.value());
    if (!unanswered)
    {
        return unanswered;
    }
    spans.push_back(span.value());
    return {};
}

// 通常モードの入力行の F3 / Shift+F3 が探す語（ADR 0174 の決定 6）。「検索: 」は打っている語、
// 「置換後: 」は置き換えずに次・前へ行くので FindState の語。ほかの入力行は値なし。
[[nodiscard]] std::optional<std::string> hopped_word(const CommandInput &input,
                                                     const FindState &find)
{
    const auto *line = std::get_if<core::SearchLine>(&input);
    if (line == nullptr)
    {
        return std::nullopt;
    }
    switch (line->prompt())
    {
    case core::InputLinePrompt::find:
        return std::string(line->text());
    case core::InputLinePrompt::replace_with:
        return find.pattern;
    case core::InputLinePrompt::search_forward:
    case core::InputLinePrompt::search_backward:
    case core::InputLinePrompt::go_to_line:
    case core::InputLinePrompt::ex:
    case core::InputLinePrompt::palette:
    case core::InputLinePrompt::substitute_confirm:
    case core::InputLinePrompt::jump_character:
    case core::InputLinePrompt::rename:
    case core::InputLinePrompt::wrap_abbreviation:
    case core::InputLinePrompt::explorer_forward:
    case core::InputLinePrompt::explorer_backward:
    case core::InputLinePrompt::explorer_new_file:
    case core::InputLinePrompt::explorer_new_folder:
    case core::InputLinePrompt::explorer_rename:
    case core::InputLinePrompt::explorer_trash_confirm:
        return std::nullopt;
    }
    std::unreachable();
}

// INSERT で本文を打った鍵か（#1363）。Vim の edit は打った文字（`<C-r>` の本文と回数の繰り返しも
// 1 文字ずつ流す）ごとに update_topline を呼ぶので、追従は 1 行ずつ歩いた答えにする。消す鍵と
// 動く鍵は 1 回の追従のまま。
[[nodiscard]] bool types_text(core::VimMode before, const core::VimEffect &effect) noexcept
{
    return before == core::VimMode::insert &&
           (std::holds_alternative<core::VimInsertString>(effect) ||
            std::holds_alternative<core::VimNewLine>(effect) ||
            std::holds_alternative<core::VimInsertAt>(effect) ||
            std::holds_alternative<core::VimReplaceRange>(effect));
}

// 鍵の終わりにキャレットを寄せて追従を頼むか。入力行が開いていれば寄せない。Ctrl-e Ctrl-y は
// engine が置いたキャレットと先頭のまま終える。追従（Vim の update_topline の写し）を頼むと
// scrolloff が先頭を戻すので、Vim の VALID_TOPLINE と同じに飛ばす（キャレットは engine がモードの
// 寄せまで済ませた・ADR 0019 の追補 #1232）。再生（`.` `@`）を返した鍵は、中で最後に流した鍵が
// 先頭を確かめ済みで終えたか（replayed_top_kept）を引き継ぐ。入れ子の再生は鍵を積むだけで、
// 積んだ鍵が後から流れるので引き継がない。ほかの鍵が前の鍵の判定を引き継ぐかは
// vim_top_still_valid の 1 か所が決める（#1374）。
[[nodiscard]] bool keeps_vim_top(const core::VimStep &step, bool replayed_top_kept)
{
    if (const auto *const navigate = std::get_if<core::VimNavigate>(&step.effect))
    {
        return navigate->topline == core::VimToplineSettle::kept;
    }
    return std::holds_alternative<core::VimReplay>(step.effect) && replayed_top_kept;
}

// 鍵が窓を動かすことを頼んだか（engine の置いた先頭が鍵の前と違う・タブや枠を替える・`ZZ` `ZQ`
// はタブを閉じて隣へ替わりうる・再生は中の鍵が動かしうる）。頼んだ鍵は行が同じでも鍵の前の窓へ
// 戻さない（#1374・#2201 のレビュー R1）。
[[nodiscard]] bool requests_window(const core::VimStep &step, const ScrollState &before)
{
    if (const auto *const navigate = std::get_if<core::VimNavigate>(&step.effect))
    {
        return navigate->first_visible != before.first_visible ||
               navigate->first_row != before.first_row;
    }
    return std::holds_alternative<core::VimSwitchTab>(step.effect) ||
           std::holds_alternative<core::VimWindowCommand>(step.effect) ||
           std::holds_alternative<core::PaneSizing>(step.effect) ||
           std::holds_alternative<core::VimDocumentCommand>(step.effect) ||
           std::holds_alternative<core::VimReplay>(step.effect);
}

// 鍵の前のキャレットの行と窓。前の鍵が先頭を確かめ済みで終え、保留の追従も無いときだけ読む
// （確かめ済みでなければ引き継ぐものが無いので、1 打鍵の道に読みを足さない・#1374）。
using HeldVimWindow = std::pair<core::LineNumber, ScrollState>;

[[nodiscard]] std::optional<HeldVimWindow> held_vim_window(const EditorState &state, bool kept)
{
    if (!kept)
    {
        return std::nullopt;
    }
    return HeldVimWindow{state.text().line_containing(state.selection().caret), state.scroll()};
}

// 前の鍵が確かめ済みにした先頭（Vim の VALID_TOPLINE）が、この鍵の後も確かめ済みのままか
// （#1374・ADR 0181 の決定 6）。判定はこの 1 か所で、入力は鍵の前のキャレットの行（line_before）・
// 鍵の後のキャレットの行と桁（caret）・Vim が changed_* を呼んだ位置（changed_from）だけ。
// changed_from は engine の印 VimStep.change が changed の鍵の最初の置き換えと空の単位の位置
// （と Vim の u_undoredo が changed_lines を呼ぶ undo / redo の行頭）で、印が空か saved_only の
// 鍵には無い。改訂番号・本文のバイト列は比べない。
// - Vim の check_cursor_moved（move.c）はカーソルの行（lnum）が変われば落とす。
// - Vim の changed_common（change.c）は、変えた行より下にカーソルがあるか、変えた行にいて
//   カーソルの桁が変えた桁以上なら落とす（changed_line_abv_curs_win /
//   changed_cline_bef_curs_win）。
//   `$x` `$D` は del_bytes がカーソルを 1 つ戻してから changed_bytes を呼ぶので落とさない。
[[nodiscard]] bool vim_top_still_valid(core::LineNumber line_before, core::TextPosition caret,
                                       const std::optional<core::TextPosition> &changed_from)
{
    if (caret.line != line_before)
    {
        return false;
    }
    if (!changed_from.has_value())
    {
        return true;
    }
    const core::TextPosition &changed = changed_from.value();
    return !(caret.line.value > changed.line.value || (caret.line.value == changed.line.value &&
                                                       caret.column.value >= changed.column.value));
}

// engine の印が持つ Vim の changed_* の位置（ADR 0181 の追補 #1374）。changed でない鍵は空。
// changed の印は必ず位置を持つ（vim_step の出口の change_marked が書く・契約 --vim-change-mark）。
// 持たなければ文書の先頭とみなし、先頭を確かめ直す側に倒す。
[[nodiscard]] std::optional<core::TextPosition> changed_position_of(const core::VimStep &step)
{
    if (!step.change.has_value() || step.change.value().kind != core::VimChange::changed)
    {
        return std::nullopt;
    }
    return step.change.value().at.value_or(
        core::TextPosition{core::LineNumber{1}, core::Column{1}});
}

// held の窓（先頭の論理行と隠れた画面行から visible_lines
// 段）にキャレットの画面行が入るか。画面行の
// 単位の窓（wrap・格子）だけが問う。答えられなければ入らないと数える（保たない側・#1374）。
[[nodiscard]] bool shows_caret(VisualTextView &view, core::TextCaret caret, const ScrollState &held)
{
    const auto at = view.position(caret);
    const core::VisualPosition first{held.first_visible, held.first_row};
    const auto last = view.shifted(
        first, static_cast<std::int64_t>(std::max<std::size_t>(held.visible_lines, 1) - 1));
    return at && last && !(at.value() < first) && !(last.value() < at.value());
}
} // namespace

// fixture と契約の harness が打つ 1 鍵（ADR 0048 の決定 8）。入力行の写しは再生と同じ
// command_key の 1 か所を通り、打った鍵なので <Esc> は取消のまま。
EditorFrame EditorController::press_vim_key(const core::VimKey &key)
{
    close_vim_keys_before(VimKeyPress{key});
    settle_tab_walk_before(false);
    begin_intent(false);
    static_cast<void>(typed_vim_key(key));
    fit_command_rows();
    return frame();
}

// fixture の harness が Vim の :normal! の意味で鍵の列を流す口（Issue #230）。1 鍵の流し方は
// press_vim_key と同じで、鍵が閉じた失敗で終わったら残りの鍵を流さない（再生の打ち切りと同じ
// deliver_vim_key の返り値で決める）。Vim は 1 鍵ごとに update_topline するので、各鍵の後に
// 追従を解決する（ADR 0129 の追補・#1154）。解決を最後に 1 回へまとめると、画面の外へ出て戻る
// 列（`G30G` `''''`）の先頭行が途中の画面を経ない値になる。窓の 1 打鍵の道はここを通らない。
// :normal! の鍵は打った鍵ではないので、`:` の行を履歴に足さない（出どころ mapped・#1528）。
EditorFrame EditorController::press_vim_keys(std::span<const core::VimKey> keys)
{
    // :normal! の鍵は打った鍵ではない（Vim の KeyTyped が偽・`<C-o>c` の後に INSERT を始め直す側・
    // ADR 0182 の決定 4）。出どころの値は map の右辺と同じ mapped を借りる（新しい値は足さない）。
    const ScopedValue<core::VimKeySource> source{unit_source_, core::VimKeySource::mapped};
    const auto failed = [this](const core::VimKey &key)
    {
        close_vim_keys_before(VimKeyPress{key});
        settle_tab_walk_before(false);
        begin_intent(false);
        const bool result = deliver_vim_key(key).has_value();
        fit_command_rows();
        settle_follow();
        return result;
    };
    for (const core::VimKey &key : keys)
    {
        if (failed(key))
        {
            break;
        }
    }
    // :normal! はキーが尽きた INSERT を Esc で終える（Vim の vgetorpeek の ex_normal_busy・回数の
    // 反復も効く）。失敗で残りを捨てた INSERT（端の PgUp / PgDn・#1246）も、`<C-o>c…<Esc>` の後に
    // 始め直した INSERT（ADR 0182 の決定 4・#2488）も同じに終える。1 つの Esc で NORMAL にならない
    // ことがある（closing_escape_limit）。Esc の失敗では抜けない（本文が上限を越える反復の Esc も
    // 失敗を返す）。
    for (std::size_t escapes = 0;
         escapes < closing_escape_limit && state_.vim().mode == core::VimMode::insert; ++escapes)
    {
        static_cast<void>(failed(core::VimKey{core::VimSpecialKey::escape}));
    }
    return frame();
}

// undo と Ctrl-r の編集でマークを直す（ADR 0152 の決定 6）。最後の変更は編集の行の行頭（Vim の
// u_undoredo の changed_lines）。edit は今の本文に効く向きの編集。整形の単位は lines に今の本文に
// 効く向きの編集の列を添える（#1997 の 2 回目のレビュー P1）。
void EditorController::undone_marks(const core::Edit &edit, const EditLines &lines)
{
    auto marks = detail::edited_marks(state_.vim_marks(), state_.text(), edit, lines);
    marks.last_change = core::VimMarkPosition{state_.text().position_of(edit.at).line, 0};
    // undo と Ctrl-r は新しい単位を始めない（Vim の u_undoredo は b_new_change
    // を立てない・#1037）。
    marks = core::vim_change_recorded(marks, marks.last_change.value(), false);
    state_ = state_.with_vim_marks(std::move(marks));
}

// Vim のモードの Ctrl+Z と Ctrl+Shift+Z（D162 の (1)・#2188）。gVim の mswin.vim と同じく `u` と
// `Ctrl-R` を `map` を通さずに流す（noremap）。VISUAL と打ちかけの待ち（回数・オペレータ・
// レジスタ・1 鍵の待ち）は先に Esc で抜ける。INSERT かは Esc の**後の**モードで決める（INSERT の
// ドラッグと `Ctrl-o` の VISUAL・`i<C-o>2` の Esc は INSERT へ戻る・レビュー 2）。INSERT なら
// `Ctrl-o` を流して打ちかけの単位を閉じ、戻した後も INSERT のまま（`<C-O>u`）。
void EditorController::history_in_vim(core::HistoryDirection direction)
{
    // IME の変換中は鍵を流さない（変換の文字と鍵が混ざらない・レビュー 2）。
    if (state_.composition().has_value())
    {
        return;
    }
    flush_key_map_pending();
    const core::VimState &vim = state_.vim();
    const bool waits = vim.count.has_value() || vim.pending.has_value() ||
                       vim.input_wait.has_value() || vim.selected_register.has_value();
    const core::VimKey key = direction == core::HistoryDirection::undo
                                 ? core::VimKey{core::VimCharacter{U'u'}}
                                 : core::VimKey{core::VimSpecialKey::control_r};
    if ((core::is_visual_mode(vim.mode) || waits) &&
        deliver_vim_key(core::VimKey{core::VimSpecialKey::escape}).has_value())
    {
        return;
    }
    if (state_.vim().mode == core::VimMode::insert &&
        deliver_vim_key(core::VimKey{core::VimSpecialKey::control_o}).has_value())
    {
        return;
    }
    static_cast<void>(deliver_vim_key(key));
}

// 窓は入力行の鍵を VimKeyPress ではなく CommandText / EditCommand / SubmitCommand /
// CancelCommand で送る。入力行（設定一覧を含む）が開いているあいだに届いた Vim の鍵は捨てる
// （ごみ箱の問いは取り消す・#1014 のレビュー n-1）。閉じていれば打った鍵の入口（`map`
// の表）を通る。
void EditorController::accept(const VimKeyPress &intent)
{
    // Emmet の印（#2321 の段 2c）はこの鍵を読んだら倒す（取るのは印の直後の `,` だけ）。
    const bool emmet_leader = std::exchange(emmet_leader_, false);
    if (state_.command_input().has_value())
    {
        static_cast<void>(declined_trash());
        return;
    }
    // 言語サーバーが起きていなければ、足すのは真偽 1 つの読みだけ（ADR 0190 の決定 10・#1962）。打
    // ったときの粒（ADR 0192 の追補・#1979）とタイプライターの音
    // （ADR 0211）がどちらもオフなら、足すのはもう 1 つの真偽 typing_watched_ の読みだけ。穴埋めの
    // 途中（#2258）も同じ入口を通る。
    // 自分で登録するスニペットの prefix ＋ Tab（ADR 0205 の決定 8）も同じ入口の 1 か所。読んだ物が
    // 無い・スイッチ snippettabvim がオフなら、この 1 分岐の中で抜ける（#2264 のレビュー m2）。
    // Emmet の `Ctrl+Y ,`（#2321 の段 2c）も、鍵で広げる言語の文書だけがこの入口を通る。閉じタグ
    // （#2429）も、閉じタグの言語でスイッチ closetag がオンの文書だけ。
    if (language_servers_.awake != 0 || typing_watched_ || snippet_.has_value() ||
        closing_tag_watched() ||
        (user_snippets_ != nullptr &&
         core::feature_enabled(state_.settings(), core::EditorFeature::snippet_tab_vim)) ||
        emmet_key_language())
    {
        typed_vim_key_with_language(intent.key, emmet_leader);
        return;
    }
    static_cast<void>(typed_vim_key(intent.key));
}

// 打った鍵の入口（ADR 0176 の決定 3・4）。表が空なら分岐 1 つで今までの道。表を引けないとき
// （通常モード・入力行・1 鍵の引数待ち）は積んだ鍵を先に流してから今の鍵を流す。
std::optional<core::VimRepeatFailure> EditorController::typed_vim_key(const core::VimKey &key)
{
    if (key_map_.mappings.empty())
    {
        return deliver_vim_key(key);
    }
    const auto &pending = state_.key_map_pending();
    const auto mode = key_map_mode(pending.empty() ? key : pending.front());
    if (!mode.has_value())
    {
        flush_key_map_pending();
        return deliver_vim_key(key);
    }
    auto step = core::key_map_step(key_map_, mode.value(), state_.key_map_pending(), key);
    return std::visit([this, &key](auto &&value)
                      { return this->typed_step(std::move(value), key); }, std::move(step));
}

// 表に無い鍵はそのまま流す。
std::optional<core::VimRepeatFailure> EditorController::typed_step(core::KeyMapPass /*pass*/,
                                                                   const core::VimKey &key)
{
    return deliver_vim_key(key);
}

// 左辺の途中は積んで待つ（engine へ渡さない・INSERT でも本文に入れない）。
std::optional<core::VimRepeatFailure> EditorController::typed_step(core::KeyMapPending /*pending*/,
                                                                   const core::VimKey &key)
{
    auto pending = state_.key_map_pending();
    pending.push_back(key);
    state_ = state_.with_key_map_pending(std::move(pending));
    map_timer_ = MapTimer::start;
    return std::nullopt;
}

// 決まった鍵の列を流し、次の待ちを積む。右辺の途中の鍵が失敗したら右辺の残りを捨て、打った鍵
// （表に無い鍵・次の右辺）は流す（ADR 0176 の追補 19・#1257）。引いた鍵の列（積んだ鍵と今の
// 鍵）はこの道でだけ作る（Pass と Pending の 1 打鍵の道で割り当てない・#1266）。
std::optional<core::VimRepeatFailure> EditorController::typed_step(core::KeyMapEmit emitted,
                                                                   const core::VimKey &key)
{
    std::vector<core::VimKey> typed = state_.key_map_pending();
    typed.push_back(key);
    const bool waits = !emitted.waiting.empty();
    state_ = state_.with_key_map_pending(std::move(emitted.waiting));
    if (waits || typed.size() > 1U)
    {
        map_timer_ = waits ? MapTimer::start : MapTimer::stop;
    }
    return delivered_units(emitted, typed);
}

// 引いたときのモードは流す前に typed の先頭から読むモード（待ちの列を置き換えてもモードは変わら
// ない）。単位ごとに流した後で残りの先頭から読むモードを読み直し、変わっていれば残りを引き直す
// （ADR 0176 の追補 22・#1266。回数の続きの `0` が残りの先頭に来たときも・追補 30・#1311）。
std::optional<core::VimRepeatFailure>
EditorController::delivered_units(const core::KeyMapEmit &emitted,
                                  std::span<const core::VimKey> typed)
{
    const auto mode = key_map_mode(typed.front());
    const std::span<const core::VimKey> keys{emitted.keys};
    std::optional<core::VimRepeatFailure> failure;
    std::size_t begin = 0;
    std::size_t read = 0;
    for (std::size_t unit = 0; unit < emitted.ends.size(); ++unit)
    {
        const std::size_t remap = emitted.remaps.at(unit);
        failure = typed_unit(
            emitted.mapped.at(unit), typed.subspan(read, emitted.reads.at(unit) - read),
            keys.subspan(begin, remap - begin), keys.subspan(remap, emitted.ends.at(unit) - remap));
        begin = emitted.ends.at(unit);
        read = emitted.reads.at(unit);
        const auto rest = typed.subspan(read);
        if (!rest.empty() && key_map_mode(rest.front()) != mode)
        {
            return typed_again(rest);
        }
    }
    return failure;
}

// 表に当たった単位の鍵は右辺の鍵（mapped）として流し、engine はマクロに積まない。代わりに打った
// 左辺を、録画が単位の前に立っていれば右辺の最初の鍵の後で積む。最初の鍵が止める `q` なら左辺も
// 録らず（R14・`nmap , q`）、2 つ目以降の `q` なら左辺は残る（`nmap Z jq` の `qajZ` は `jZ`）。
// 右辺が録画を始めたら左辺は録らない（R15・Vim の gotchars は左辺を読んだ時点で録る・ADR 0176 の
// 追補 32・33・#1312）。
std::optional<core::VimRepeatFailure>
EditorController::typed_unit(bool mapped, std::span<const core::VimKey> lhs,
                             std::span<const core::VimKey> plain,
                             std::span<const core::VimKey> remapped)
{
    if (!mapped)
    {
        return delivered_unit(plain, remapped);
    }
    using HeldLhs = std::optional<std::span<const core::VimKey>>;
    const ScopedValue<core::VimKeySource> source{unit_source_, core::VimKeySource::mapped};
    const ScopedValue<HeldLhs> held{
        held_lhs_, state_.vim().macro_recording.has_value() ? HeldLhs{lhs} : HeldLhs{}};
    auto failure = delivered_unit(plain, remapped);
    recorded_held_lhs();
    return failure;
}

void EditorController::recorded_held_lhs()
{
    if (!held_lhs_.has_value())
    {
        return;
    }
    const auto lhs = held_lhs_.value();
    held_lhs_ = std::nullopt;
    auto vim = state_.vim();
    core::vim_macro_typed(vim, lhs);
    state_ = state_.with_vim(std::move(vim));
}

// plain はそのまま、remapped は 1 鍵ごとに流す時点のモードで 1 段だけ引き直して流す（Vim は
// 右辺の鍵も読む時点の State で引く・ADR 0176 の追補 26・#1276）。途中の鍵が失敗したら単位の
// 残りを捨てる（追補 19）。引いた右辺は流す前に写す（流した鍵の `:nmap` が表を作り直しうる）。
std::optional<core::VimRepeatFailure>
EditorController::delivered_unit(std::span<const core::VimKey> plain,
                                 std::span<const core::VimKey> remapped)
{
    auto failure = delivered_keys(plain);
    while (!failure.has_value() && !remapped.empty())
    {
        const auto [count, found] =
            core::rhs_unit_step(key_map_, key_map_mode(remapped.front()), remapped);
        const auto unit = remapped.first(count);
        remapped = remapped.subspan(count);
        // 当たらなければ found は単位の鍵そのもの（写さない）。当たれば表の右辺なので写す。
        failure = found.data() == unit.data()
                      ? delivered_keys(found)
                      : delivered_keys(std::vector<core::VimKey>(found.begin(), found.end()));
    }
    return failure;
}

// keys を順に流し、失敗した鍵で止めてその答えを返す。
std::optional<core::VimRepeatFailure>
EditorController::delivered_keys(std::span<const core::VimKey> keys)
{
    for (const core::VimKey &key : keys)
    {
        auto failure = deliver_vim_key(key);
        recorded_held_lhs();
        if (failure.has_value())
        {
            return failure;
        }
    }
    return std::nullopt;
}

// 表を引けないモード（1 鍵の引数待ち・入力行）の間は 1 鍵ずつそのまま流してモードを読み直し、
// 引けるモードに戻ったら残りを打った鍵の入口で引く（Vim は鍵ごとに今の State で引く・#1266）。
std::optional<core::VimRepeatFailure>
EditorController::typed_again(std::span<const core::VimKey> rest)
{
    if (!state_.key_map_pending().empty())
    {
        map_timer_ = MapTimer::stop;
    }
    state_ = state_.with_key_map_pending({});
    std::optional<core::VimRepeatFailure> failure;
    while (!rest.empty() && !key_map_mode(rest.front()).has_value())
    {
        failure = deliver_vim_key(rest.front());
        rest = rest.subspan(1);
    }
    if (rest.empty())
    {
        return failure;
    }
    state_ =
        state_.with_key_map_pending(std::vector<core::VimKey>(rest.begin(), std::prev(rest.end())));
    return typed_vim_key(rest.back());
}

std::optional<core::VimMapMode>
EditorController::key_map_mode(const core::VimKey &front) const noexcept
{
    if (state_.mode() != core::EditMode::vim || state_.command_input().has_value())
    {
        return std::nullopt;
    }
    return core::vim_map_mode_of(state_.vim(), front);
}

void EditorController::flush_key_map_pending()
{
    if (state_.key_map_pending().empty())
    {
        return;
    }
    const std::vector<core::VimKey> waited = state_.key_map_pending();
    // 待っていた鍵は使う人が打った鍵なので、タイマー（MapTimeout）や意図の入口（IME の確定・
    // クリック）で流れても、まだ触っていない場所の既定の字を先に消す（#2258 の 2 回目のレビュー
    // m1）。再生は別の道（flushed_replay）で、再生の中は replay_depth_ が止める。
    const ScopedValue<bool> snippet_watch{snippet_watch_, snippet_watch_ || snippet_.has_value()};
    state_ = state_.with_key_map_pending({});
    map_timer_ = MapTimer::stop;
    const auto mode = key_map_mode(waited.front());
    if (mode.has_value())
    {
        static_cast<void>(
            delivered_units(core::key_map_flush(key_map_, mode.value(), waited), waited));
        return;
    }
    for (const core::VimKey &key : waited)
    {
        static_cast<void>(deliver_vim_key(key));
    }
}

void EditorController::discard_key_map_pending()
{
    if (state_.key_map_pending().empty())
    {
        return;
    }
    state_ = state_.with_key_map_pending({});
    map_timer_ = MapTimer::stop;
}

void EditorController::accept(const MapTimeout &)
{
    if (state_.key_map_pending().empty())
    {
        repaint_ = false;
        return;
    }
    flush_key_map_pending();
}

void EditorController::refresh_key_map()
{
    key_map_ = core::key_map_of(state_.settings()).value_or(core::KeyMap{});
}

// 再生の鍵の口（ADR 0048 の決定 8）。入力行が開いていれば鍵を窓と同じ入力行の intent に写し、
// 閉じていれば engine へ流す。確定した検索の鍵は入力行を経ずに engine へ。入力行の鍵は
// 失敗しない。失敗を返すのは engine の鍵（入力行の確定が送る検索の鍵を含む）だけ。
std::optional<core::VimRepeatFailure> EditorController::deliver_vim_key(const core::VimKey &key)
{
    // 言語サーバーが running の窓で打った鍵の間だけ（#1962）。ほかは真偽 1 つの読み。
    if (typed_watch_)
    {
        watched_vim_key(key);
    }
    // 穴埋めのまだ触っていない場所は、打った鍵が engine に届く所で既定の字を消す（#2258）。
    if (snippet_watch_ && snippet_field_cleared_before(key))
    {
        return std::nullopt;
    }
    if (!state_.command_input().has_value())
    {
        // 再生の中で入力行を取り消した後の鍵も、engine へ流す前に同じ 1
        // か所で待ちを捨てる（#1549）。
        settle_vim_line();
        return step_vim(key);
    }
    // 入力行の鍵は先頭を確かめない（確定が流す engine の鍵は stepped_vim が置き直す・#1232）。
    vim_top_kept_ = false;
    return std::visit([this](const auto &value) { return this->command_key(value); }, key);
}

std::optional<core::VimRepeatFailure> EditorController::command_key(const core::VimCharacter &key)
{
    // `<NL>`（Ctrl-J）は Vim の `:` `/` `?` の行では Enter と同じ（c_<NL>・`"ayy@a` で Ex の行が
    // 流れる・#1696）。`Ctrl-R` の後ならレジスタの名前の側（何もしない）。
    if (key.code == U'\n' && vim_command_line_active() && !state_.command_register_wait())
    {
        return confirmed_command();
    }
    std::string utf8;
    core::append_utf8(utf8, key.code);
    accept(CommandText{std::move(utf8)});
    return std::nullopt;
}

std::optional<core::VimRepeatFailure>
EditorController::command_key(const core::VimSearchPattern &key)
{
    return step_vim(core::VimKey{key});
}

// 写しを読みうる状態と鍵なら、鍵を流す直前に OS の本文を読んで engine に置く（ADR 0051 の決定 3）。
// `:set clipboard=unnamed` の `p` `P` は無名へ、ほかは `"+` の写しへ置く（追補（#848）の決定 D）。
// 読めなければ空のレジスタを置き、engine が空のレジスタと同じに拒む。
void EditorController::load_vim_clipboard(const core::VimKey &key)
{
    if (!core::vim_reads_clipboard(state_.vim(), key))
    {
        return;
    }
    place_vim_clipboard(core::vim_reads_unnamed_clipboard(state_.vim(), key));
}

void EditorController::place_vim_clipboard(bool unnamed)
{
    auto value = clipboard_register();
    state_ = state_.with_vim(unnamed ? core::vim_unnamed_loaded(state_.vim(), std::move(value))
                                     : core::vim_clipboard_loaded(state_.vim(), std::move(value)));
}

// `"+` へ書いた本文は文書の改行で OS へ出す（ADR 0051 の決定 7・Ctrl+C と同じ形）。書けなくても
// 本文と無名は engine の結果のまま（copy_selection と同じ）で、知らせだけ出す
// （ADR 0134 の決定 3）。
void EditorController::send_vim_clipboard(const std::optional<core::VimRegister> &written)
{
    if (!written.has_value())
    {
        return;
    }
    static_cast<void>(clipboard_written(with_document_newlines(
        core::vim_clipboard_text_of(written.value()), core::newline_of(state_.line_ending()))));
}

std::optional<core::VimRepeatFailure> EditorController::step_vim(const core::VimKey &key)
{
    load_vim_clipboard(key);
    // 打鍵で自動に開いた面が出ている間は録画の形が違う（#1971）。面が無ければ欄を 1 つ読むだけ。
    if (completion_.has_value() && completion_.value().triggered)
    {
        return triggered_step_vim(key);
    }
    // 補完を始める鍵の直前に候補の写しを置き、鍵の後に engine の補完を面へ写す（#1845・ADR 0169 の
    // 決定 3）。補完の鍵でなく面も開いていなければ、どちらも欄を 1 つ読むだけで抜ける。
    offer_vim_completion(key);
    const auto failure = stepped_vim(VimStepSource{key});
    follow_vim_completion();
    return failure;
}

// 打鍵で自動に開いた面から移った engine の補完は、補完の鍵をマクロに積まず、確定した語を打った本文
// として積む（D109・#1971）。補完の鍵でない鍵の前に確定して語を積み（engine が鍵の前に確定するのと
// 同じ判定 vim_completion_ends）、Ctrl-y は確定して閉じるだけ（engine の Ctrl-y と同じ状態）。
std::optional<core::VimRepeatFailure> EditorController::triggered_step_vim(const core::VimKey &key)
{
    if (triggered_in_engine())
    {
        const auto *special = std::get_if<core::VimSpecialKey>(&key);
        if (special != nullptr && *special == core::VimSpecialKey::control_y)
        {
            close_completion();
            return std::nullopt;
        }
        if (core::vim_completion_ends(state_.vim(), key))
        {
            close_completion();
        }
    }
    offer_vim_completion(key);
    const ScopedValue<core::VimKeySource> source{
        unit_source_, triggered_completion_key(key) ? core::VimKeySource::mapped : unit_source_};
    const auto failure = stepped_vim(VimStepSource{key});
    follow_vim_completion();
    return failure;
}

std::optional<core::VimRepeatFailure> EditorController::stepped_vim(const VimStepSource &source)
{
    const core::VimMode before = state_.vim().mode;
    auto measured = measured_vim_step(source);
    if (!measured)
    {
        layout_failure_ = measured.error();
        // 契約の破れは描画の作り直しでは直らないので、鍵を拒否して 1 行知らせる（ADR 0133 の
        // 追補 2026-10-18）。layout を作れない失敗は ui が作り直す（知らせは出さない）。
        switch (measured.error())
        {
        case TextLayoutFailure::inconsistent:
            state_ =
                state_.with_command_message(ui_notice(core::UiMessage::notice_layout_inconsistent));
            break;
        case TextLayoutFailure::unavailable:
            break;
        }
        return core::VimRepeatFailure::refused;
    }
    // 次の VimState は applied_vim_step が状態へ移す（#2305）。以後 step.next は読まない（鍵の後の
    // モードは after）。
    core::VimStep &step = measured.value();
    const core::VimMode after = step.next.mode;
    // 前の鍵が先頭を確かめ済みで終えたときだけ、鍵の前の行と窓を覚える（#1374）。
    const auto held = held_vim_window(state_, vim_top_kept_ && !pending_follow_.has_value());
    // Vim が changed_* に渡した位置は engine の印が持つ（ADR 0181 の追補 #1374）。u と Ctrl-r は
    // 効果を写すときに戻した行を足す（note_vim_undone）。
    vim_changed_from_ = changed_position_of(step);
    const bool outer_landed = std::exchange(vim_effect_landed_, false);
    applied_vim_step(step, before);
    // 診断の鍵は跳べたら成功の歩（engine の失敗を読み替える・#1939 のレビュー R3 の推奨 3）。
    const bool landed = std::exchange(vim_effect_landed_, outer_landed);
    const core::Offset command_caret = settle_vim_step(
        step, before, after,
        held.has_value() && !requests_window(step, held.value().second) ? held : std::nullopt);
    // 鍵の終わりに、動かなかった・消えた前の位置を戻す（決定 5・Vim の checkpcmark）。
    check_vim_marks();
    restart_due_vim_insert(command_caret);
    // 再生（`.` `@`）の中の鍵が失敗したら、再生を返した鍵の失敗にする（Issue #983）。
    return step_failure(landed ? std::nullopt : step.failure, replay_failure_);
}

// INSERT の `Ctrl-o` の命令が終わった鍵の後に始め直す（ADR 0182 の決定 2）。効果を写して NORMAL の
// 寄せと窓の先頭の判定（#1374）を済ませた後なので、engine の位置の規則は Vim の normal_cmd
// の終わりの カーソルを読む。`.` の再生の鍵が列に残る間は始め直さない（Vim の
// stuff_empty()）。マクロの鍵は typeahead なので待たない。command_caret は寄せの前のキャレット。
void EditorController::restart_due_vim_insert(core::Offset command_caret)
{
    if (!core::vim_insert_restart_due(state_.vim()) ||
        (!replay_levels_.empty() && replay_levels_.front().kind == core::VimReplayKind::repeat))
    {
        return;
    }
    restart_vim_insert(command_caret);
}

// 印を待つ間に engine の外で終わった命令（Ex の行・検索の取消・クリック）の後に始め直す（決定 8）。
// 入力行がまだ開いていれば（Ex が別の入力行を開いた）始め直さない。命令が INSERT へ入ったまま
// （印を保ったオペレータ待ちの `c:5<CR>`・#1549）なら、その INSERT の Esc の後に鍵の出口が始め
// 直すので、ここでは始め直さない（Vim 9.1 の実測・まとめ枝 #1563）。
void EditorController::resume_vim_insert()
{
    if (state_.mode() != core::EditMode::vim || state_.command_input().has_value() ||
        state_.vim().mode == core::VimMode::insert || !core::vim_insert_paused(state_.vim()))
    {
        return;
    }
    restart_vim_insert(state_.selection().caret);
}

// 始め直しの 1 歩（決定 2）。何を始め直すかは engine の vim_restarted_insert が決め、写しは鍵と同じ
// stepped_vim を通る（NORMAL → INSERT の出入りで undo を区切る）。
void EditorController::restart_vim_insert(core::Offset command_caret)
{
    static_cast<void>(stepped_vim(VimStepSource{InsertRestartRequest{command_caret}}));
}

// engine の答えを状態へ写す（モード・undo の区切り・戻り先・マーク・効果・知らせ・
// クリップボード）。step.next は状態へ移すので、この後は読まない。
void EditorController::applied_vim_step(core::VimStep &step, core::VimMode before)
{
    const core::VimMode after = step.next.mode;
    // 鍵ごとに通るので、状態も次の VimState も写さずに移す（#2305）。
    state_ = std::move(state_).with_vim(std::move(step.next));
    // INSERT の出入りが undo の区切り（ADR 0012 の決定 6 / ADR 0009 の決定 3 の Vim 側）。
    if (before != after && before != core::VimMode::insert)
    {
        state_ = state_.with_history(state_.history().sealed());
    }
    // オペレータと VISUAL の戻り先（ADR 0052 の決定 7）。効果を写す前にキャレットを置くので、
    // replace が覚える戻り先は Vim の保存の瞬間のカーソルと同じになる。スクロールは効果の後で追う。
    if (step.restore.has_value())
    {
        state_ = state_.with_selection(core::collapsed_at(step.restore.value()));
    }
    // マークは効果を写す前に置く。飛ぶ鍵が置いた前の位置もオペレータの編集で直る（ADR 0152 の
    // 決定 2・6・Vim の setpcmark の後の mark_adjust）。
    adopt_vim_marks(step.marks);
    perform_vim_effect(step);
    placed_after_effect(state_, step);
    // 鍵の中で Vim の edit() が先頭を確かめた所へ、鍵の終わりの追従の前に歩く（#1374・`r<CR>`）。
    // 前の打鍵の歩きがまだ解かれずに残っていれば、そちらを残してこの位置は捨てる（歩きの段は
    // 1 つ・解決は読む所で 1 回・ADR 0128）。描く前に鍵が続いたときだけ起きる（V-1543c の L1）。
    if (step.edit_topline.has_value() && !walked_follow_.has_value())
    {
        walked_follow_ = step.edit_topline;
    }
    // Ex の番地が探したパターンは検索の履歴に入る（Vim の do_search の SEARCH_HIS・#2084）。
    for (const std::string &pattern : step.searched)
    {
        state_ = state_.with_search_history(state_.search_history().remembered(pattern));
    }
    // 検索の報せは Ex の結果と同じ 1 本に出し、次の入力で消える（ADR 0032 の決定 5）。
    if (step.notice.has_value())
    {
        state_ = state_.with_command_message(core::vim_search_message(step.notice.value()));
    }
    // 文書の上限で断った鍵は 1 行知らせる（#1341）。自分の失敗だけを見るので、再生の中で断った鍵の
    // 1 回だけ出て、再生を返した鍵では重ねない。鍵の失敗なので鳴らさない（ADR 0153 の決定 2）。
    if (step.failure == std::optional{core::VimRepeatFailure::too_large})
    {
        state_ = state_.with_command_message(core::DisplayText::parse(too_long_notice).value());
    }
    // 書けなかった知らせは検索の報せの後に置き、同じ鍵で両方起きたら書けなかった方を見せる。
    send_vim_clipboard(step.clipboard);
    if (before == core::VimMode::insert && before != after)
    {
        state_ = state_.with_history(state_.history().sealed());
    }
}

// 鍵の効果を写す。印は効果を写す間だけ置き、置き換えが積めば消え、残れば空の単位になる（ADR 0181
// の決定 3）。再生（`.` `@`）の中の鍵は自分の印を置いて外の鍵の印へ戻す。
void EditorController::perform_vim_effect(const core::VimStep &step)
{
    const auto outer_change =
        std::exchange(vim_change_, step.change.has_value() ? std::optional{step.change.value().kind}
                                                           : std::nullopt);
    const ScopedValue<bool> effecting{in_vim_effect_, true};
    const core::Offset restore = state_.selection().caret;
    switch (step.lines_left)
    {
    case core::VimLinesLeft::some:
        // 写し先が足りなければここでコンパイルが落ちる＝効果が増えたことに機械が気づく（CPP-002）。
        std::visit([this](const auto &value) { this->perform(value); }, step.effect);
        break;
    case core::VimLinesLeft::none:
        remove_every_line(step);
        break;
    }
    push_empty_unit(restore, changed_position_of(step));
    vim_change_ = outer_change;
}

// engine は除いた本文の全部の行を消したので、eol の文書なら最後の改行も同じ 1 つの置き換えで消して
// 空の本文にする（ADR 0188 の決定 3 (a)・Vim の ML_EMPTY）。旗は立ったままで、Vim のモードの編集で
// 空でなくなれば replace が最後の改行を足し直す。除いていない本文は効果のまま。
void EditorController::remove_every_line(const core::VimStep &step)
{
    if (&state_.vim_text() == &state_.text())
    {
        std::visit([this](const auto &value) { this->perform(value); }, step.effect);
        return;
    }
    replace(core::OffsetRange{core::Offset{0}, core::Offset{state_.text().size_bytes()}},
            std::string_view{}, core::EditBoundary::separate);
    move_caret_to(core::Offset{0}, core::SelectionAnchoring::collapse);
}

// 鍵の前の保留の追従が無いか打った本文の追従だけなら、この鍵の追従は歩いた答えにできる
// （#1363）。打った本文でない保留（INSERT の前の移動）が残っていれば、解決は 1 回の追従のまま
// （鍵ごとに解決しない・ADR 0128 / 0129 の決定 2。fixture の再生は鍵ごとに解決する）。
void EditorController::note_follow_before_key()
{
    follow_walks_ = !pending_follow_.has_value() || pending_typed_;
    caret_before_key_ = state_.selection().caret;
}

// 打った本文の鍵・キャレットを動かさない鍵（回数の数字や `"a` の待ちなど）・INSERT へ入る近い鍵
// （`a` `o` `i` `A` など・下へ 1 行まで）は歩きを妨げない（#1363）。Vim は INSERT へ入った後の
// edit() の最初の周で update_topline を呼ぶので、入る鍵の 1 行の移動は窓を最小だけ送り、歩いた
// 答えと同じになる。`.` と `@` の中の INSERT もこの道（再生の頭の `10a` の数字も止めない）。
void EditorController::mark_typed_follow(core::VimMode before, core::VimMode after,
                                         const core::VimStep &step)
{
    if (!pending_follow_.has_value() || !follow_walks_)
    {
        return;
    }
    if (types_text(before, step.effect) || stepped_near(before, after))
    {
        pending_typed_ = true;
        walked_follow_ = pending_follow_;
    }
}

// キャレットが動かなかったか、INSERT へ入る鍵で鍵の前のキャレットが追従を頼んだ行の 1 行上の
// 行頭より後ろにあるか（下へ 1 行まで）。上へ動く鍵は歩きの答えを変えない（歩きは窓の下側の
// 枝だけ）。`gi` の遠い跳びは 1 回の追従のまま。
bool EditorController::stepped_near(core::VimMode before, core::VimMode after) const
{
    if (state_.selection().caret.value == caret_before_key_.value)
    {
        return true;
    }
    if (before == core::VimMode::insert || after != core::VimMode::insert)
    {
        return false;
    }
    const std::size_t line = pending_follow_.value().line.value;
    return caret_before_key_.value >=
           state_.text().line_start(core::LineNumber{std::max<std::size_t>(line, 2) - 1}).value;
}

// 飛ぶ鍵の後だけ前の位置を確かめる（決定 5）。飛ばなかった鍵は位置を引かない。
void EditorController::check_vim_marks()
{
    if (!state_.vim_marks().prior_context.has_value())
    {
        return;
    }
    state_ = state_.with_vim_marks(core::vim_marks_checked(
        state_.vim_marks(), core::vim_mark_position_of(state_.text(), state_.selection().caret)));
}

void EditorController::adopt_vim_marks(const std::optional<core::VimMarks> &marks)
{
    if (marks.has_value())
    {
        state_ = std::move(state_).with_vim_marks(marks.value());
    }
}

// 鍵の終わりの寄せ（keeps_vim_top の判定を覚えてから寄せる・ADR 0019 の追補 #1232）。再生を
// 返した外側の鍵が引き継ぐのは、再生がいま終わったとき（入れ子なら鍵を積んだだけ）だけ。
// before は鍵の前のモード（INSERT で打った本文の追従の印・#1363）。held
// は前の鍵が先頭を確かめ済みで
// 終え、この鍵が窓の送りを頼まなかったときの鍵の前のキャレットの行と窓（#1374）。引き継ぐかは
// NORMAL の寄せの後のキャレットで vim_top_still_valid が決め（Vim の changed_common は del_bytes が
// カーソルを戻した後に呼ばれる）、窓を戻せなければ（keep_vim_window）今までの追従のまま確かめ直す。
core::Offset EditorController::settle_vim_step(const core::VimStep &step, core::VimMode before,
                                               core::VimMode after,
                                               const std::optional<HeldVimWindow> &held)
{
    // 寄せの前のキャレット（INSERT の `Ctrl-o` の始め直す位置が読む・ADR 0182 の決定 2）。
    const core::Offset command_caret = state_.selection().caret;
    const bool kept = keeps_vim_top(step, !replay_depth_.has_value() && vim_top_kept_);
    vim_top_kept_ = kept;
    if (!state_.command_input().has_value() && !kept)
    {
        settle_vim_caret();
        vim_top_kept_ = held.has_value() && still_valid_vim_top(held.value()) &&
                        keep_vim_window(held.value().second);
    }
    else if (!kept && held.has_value())
    {
        vim_top_kept_ = still_valid_vim_top(held.value());
    }
    mark_typed_follow(before, after, step);
    return command_caret;
}

// 鍵の後のキャレットと、この鍵が changed_* を呼んだ位置で、前の鍵の先頭がまだ確かめ済みか
// （vim_top_still_valid の入力を作るだけ・#1374）。
bool EditorController::still_valid_vim_top(const HeldVimWindow &held) const
{
    return vim_top_still_valid(held.first, state_.text().position_of(state_.selection().caret),
                               vim_changed_from_);
}

// engine に文字組みの値を渡す窓か（wrap か格子で、幅がある）。VimLayoutView と先頭を保つ判定が
// 共用する 1 本（#1374）。
bool EditorController::vim_rows_layout() const noexcept
{
    return view_geometry_.width > 0 && (state_.settings().wrapping == core::LineWrapping::wrap ||
                                        state_.display() == core::DisplayForm::grid);
}

// 鍵の前の窓（縦の先頭の論理行と隠れた画面行）を保つ。保つのはキャレットがその窓に見えたまま
// のときだけで、横の送りは追う（Vim の curs_columns の leftcol）。画面行の単位の窓（wrap・格子）で
// キャレットが先頭の行にいるときは保たない（Vim の curs_columns は窓より高い先頭の行の中で
// w_skipcol を動かす・#1374）。保たないときは効果と保留の追従をそのまま残して
// false（今までと同じ）。
// 保つときは保留の追従を捨てるので、文字組みは画面行の窓の見える判定と横の追従の分だけ読む。
bool EditorController::keep_vim_window(const ScrollState &held)
{
    const core::Offset caret = state_.selection().caret;
    const bool rows = vim_rows_layout();
    if (pending_clamp_ || (rows && state_.text().line_containing(caret) == held.first_visible))
    {
        return false;
    }
    const ScrollState followed = state_.scroll();
    const auto pending = std::exchange(pending_follow_, std::nullopt);
    state_ = state_.with_scroll(ScrollState{held.first_visible, followed.visible_lines,
                                            held.first_row, followed.horizontal});
    auto view = visual_view();
    const auto text_caret =
        core::TextCaret{state_.text().position_of(caret), state_.caret_affinity()};
    const auto horizontal = view.followed_horizontal(text_caret);
    if (!horizontal || (rows && !shows_caret(view, text_caret, held)))
    {
        pending_follow_ = pending;
        state_ = state_.with_scroll(followed);
        return false;
    }
    auto kept = state_.scroll();
    kept.horizontal = horizontal.value();
    state_ = state_.with_scroll(kept);
    return true;
}

void EditorController::settle_vim_caret()
{
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return;
    case core::EditMode::vim:
        break;
    }
    switch (state_.vim().mode)
    {
    // VISUAL のキャレットは行の内容の終わりにも載る。寄せるのは NORMAL へ戻るときだけ
    // （ADR 0018 の決定 6）。選択も畳まない。
    case core::VimMode::insert:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        return;
    case core::VimMode::normal:
        break;
    }
    move_caret_to(core::vim_resting_caret(state_.vim_text(), state_.selection().caret),
                  core::SelectionAnchoring::collapse);
}

// Delete / Backspace の DeleteText・InsertText・貼り付けと切り取り・Ctrl+Z / Ctrl+Y・SelectAll は
// engine の鍵を通らずに本文とキャレットを動かす。そのため Vim の NORMAL と VISUAL の
// キャレットを、1 文字の途中（結合文字の手前）や NORMAL の行の最後の文字の先へ置きうる。
// 意図ごとに寄せを書かず、入口の終わりで 1 回だけ見る（ADR 0053 の追補 #1309）。
// 寄せの規則は既存の 2 本: NORMAL は settle_vim_caret（vim_resting_caret）、
// VISUAL は行の桁の写し vim_line_and_column（行の内容の終わりは保つ・広げた選択の錨は
// 動かさない）。INSERT は寄せない（Vim 9.1 の INSERT の挿入点は結合文字の手前にも立つ・
// 決定 2）。engine を通った鍵は stepped_vim が寄せているので、入力行が開いていなければ
// 引き直さない（決定 3）。外れていなければ何もしない（画面も追わない）。
void EditorController::keep_vim_character(const EditorIntent &intent)
{
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return;
    case core::EditMode::vim:
        break;
    }
    // eol の文書の隠した最後の空の行（ADR 0188 の決定 4）。Ctrl+End・Ctrl+A など engine を通らない
    // 移動と選択が端を置いても、キャレットと選択の端は除いた本文の中へ収める。収めるのはここの
    // 1 か所（INSERT も）。
    const std::size_t shown = state_.vim_text().size_bytes();
    if (state_.selection().caret.value > shown || state_.selection().anchor.value > shown)
    {
        const core::Selection over = state_.selection();
        state_ =
            state_.with_selection(core::Selection{core::Offset{std::min(over.anchor.value, shown)},
                                                  core::Offset{std::min(over.caret.value, shown)}});
    }
    if (std::holds_alternative<VimKeyPress>(intent) && !state_.command_input().has_value())
    {
        return;
    }
    const core::Selection selection = state_.selection();
    const core::TextBuffer &text = state_.vim_text();
    switch (state_.vim().mode)
    {
    case core::VimMode::insert:
        return;
    case core::VimMode::normal:
        if (!(core::vim_resting_caret(text, selection.caret) == selection.caret))
        {
            settle_vim_caret();
        }
        return;
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        break;
    }
    const core::LineNumber line = text.position_of(selection.caret).line;
    const core::Offset kept =
        core::vim_line_and_column(text, line, selection.caret.value - text.line_start(line).value);
    if (kept == selection.caret)
    {
        return;
    }
    // 畳んだ選択は畳んだまま寄せる。
    const core::Offset anchor = selection.anchor == selection.caret ? kept : selection.anchor;
    state_ = state_.with_selection(core::Selection{anchor, kept});
    follow_caret();
}

// Vim の効果を本文に写すときの undo の区切り（ADR 0015 の決定 5）。INSERT にいるあいだの編集は
// 直前の Edit に吸収して 1 単位にし、NORMAL の編集（x d p）は単位を切る。
// VimInsertAtはEsc時の反復も持つため、明示した境界を使う（ADR 0028）。
core::EditBoundary EditorController::vim_boundary() const noexcept
{
    switch (state_.vim().mode)
    {
    case core::VimMode::insert:
        return core::EditBoundary::absorb;
    case core::VimMode::normal:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        return core::EditBoundary::separate;
    }
    std::unreachable();
}

void EditorController::perform(const core::VimNoEffect &) {}

// VISUAL の `:` は先にキャレットを選択の先の端へ置いて選択を畳み、入力行の先に範囲（`'<,'>`・
// 回数の `.,.+N`）を置く（ADR 0022 の追補 #1526）。範囲は 256 bytes に届かないので入る。
// キャレットを置く形（VISUAL から開いた行）は、入力行が開いている間だけ前の選択を描く印を立てる
// （#1572・倒れるのは with_command_input）。
void EditorController::perform(const core::VimOpenCommandLine &effect)
{
    if (effect.caret.has_value())
    {
        move_caret_to(effect.caret.value(), core::SelectionAnchoring::collapse);
    }
    const auto line = core::CommandLine::empty(state_.themes())
                          .with_fonts(given_fonts())
                          .with_language(state_.display_language())
                          .with_typing_sounds(typing_sound_material_);
    state_ = state_
                 .with_command_input(
                     effect.range.empty() ? line : line.inserted(effect.range).value_or(line))
                 .with_visual_command_line(effect.caret.has_value());
    vim_line_open_ = true;
    note_recorded_line();
}

void EditorController::perform(const core::VimOpenSearch &effect)
{
    const ScrollState origin = settled_scroll();
    state_ = state_.with_command_input(core::SearchLine::opened(effect.direction));
    state_ = state_.with_search_preview(
        SearchPreview{std::nullopt, origin, state_.text().position_of(state_.selection().caret)});
    vim_line_open_ = true;
}

// 入力行が変わるたびに 1 か所で呼ぶ（ADR 0041 の決定 3）。画面は毎回 origin から数え直すので、
// 打ち直しても同じ入力なら同じ位置に見える。当たりが無ければ origin のまま。
void EditorController::update_search_preview()
{
    const auto &preview = state_.search_preview();
    if (!preview.has_value())
    {
        // 面の `/` `?` は本文の preview を持たず、面の選択だけを動かす（#2119 の段 1）。
        preview_explorer_search();
        return;
    }
    SearchPreview shown = preview.value();
    shown.match = previewed_match(state_, shown);
    const auto match = shown.match;
    restore_search_origin(shown.origin);
    state_ = state_.with_search_preview(shown);
    if (match.has_value())
    {
        follow_position(match.value());
    }
}

// Ctrl-G / Ctrl-T（ADR 0043 の決定 2）。検索の入力行が開いていて incsearch が当たりを見せている
// ときだけ動く。向きは本文の順（Ctrl-G は下・Ctrl-T は上）で `/` `?` に依らない。確定の鍵は起点から
// 検索の向きへ回数ぶん探すので、起点は新しい当たりから検索の向きの逆へ同じ回数だけ戻った当たりに
// 置く（`/` の Ctrl-G では今の当たりになる）。折り返しは vim_find_match
// の規則のままで報せは出さない。
void EditorController::accept(const StoreVimRegister &intent)
{
    state_ = state_.with_vim(core::vim_register_stored(state_.vim(), intent.name, intent.value));
}

void EditorController::accept(const SearchHop &intent)
{
    // 変換中の鍵は IME のもの。検索の行の変換中は当たりを動かさない（ADR 0061 の #635 の追記）。
    // 変換中かは ui と同じ述語 is_composing の 1 本で見る。
    if (is_composing())
    {
        return;
    }
    // 入力行が無ければ F3 / Shift+F3 と一覧の「次を検索」「前を検索」、「検索: 」が開いていれば
    // Enter と同じ当たりへの移動（ADR 0174 の決定 6）。
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        repeat_find(intent.relative);
        return;
    }
    const auto word = hopped_word(input.value(), state_.find());
    if (word.has_value())
    {
        // 「検索: 」「置換後: 」の F3 は Enter と同じ確定なので、あふれた行は同じ 1 か所で断る
        // （キャレット・語・最後の検索を変えない・ADR 0022 の追補 #1568）。
        if (refused_overflow())
        {
            return;
        }
        static_cast<void>(hop_find(word.value(), intent.relative, false));
        return;
    }
    const core::SearchLine *line = previewed_line(state_);
    const auto preview = state_.search_preview();
    if (line == nullptr || !preview.has_value() || !preview.value().match.has_value())
    {
        return;
    }
    const auto pattern = hopped_pattern(*line, state_);
    if (!pattern.has_value())
    {
        return;
    }
    const std::size_t count = core::vim_search_count(state_.vim());
    const bool wrapscan = state_.vim().wrapscan;
    const auto match = found_match(
        state_.vim_text(), pattern.value(),
        core::VimMatchRequest{preview.value().match.value(), intent.relative, count, wrapscan});
    if (!match.has_value())
    {
        return;
    }
    const auto from = hop_start(
        state_.vim_text(), pattern.value(),
        core::VimMatchRequest{match.value(), core::opposite(line->direction()), count, wrapscan});
    if (!from.has_value())
    {
        return;
    }
    state_ = state_.with_search_preview(
        SearchPreview{match, preview.value().origin, from.value(), core::VimMatchOrigin::placed});
    follow_position(match.value());
}

// 見えている行数は入力中に窓の大きさで変わり得るので、戻すのは先頭行だけ。
void EditorController::restore_search_origin(const ScrollState &origin)
{
    const std::size_t visible = settled_scroll().visible_lines;
    state_ = state_.with_scroll(
        ScrollState{origin.first_visible, visible, origin.first_row, origin.horizontal});
}

// Vim の外から来た割り込み（クリック・Ctrl+Z・全選択・別経路の編集）。どれが割り込みかは
// ここが決め、何を捨てるかは engine の純関数 vim_interrupted が決める（Issue #92 / ARC-004）。
// undo の単位を切るのは履歴を持つこちらの仕事（ADR 0028 の決定 3）。
void EditorController::interrupt_vim_insert()
{
    if (state_.vim().mode == core::VimMode::insert)
    {
        state_ = state_.with_vim(core::vim_interrupted(state_.vim()))
                     .with_history(state_.history().sealed());
    }
}

// 印を待つ間の割り込みは印を捨てて NORMAL のまま（ADR 0182 の決定 8）。何を捨てるかは
// vim_interrupted が決める。engine の効果を写す replace の道は通らない（`<C-o>x`
// は割り込みでない）。
void EditorController::interrupt_vim_pause()
{
    if (core::vim_insert_paused(state_.vim()))
    {
        state_ = state_.with_vim(core::vim_interrupted(state_.vim()));
    }
}

void EditorController::interrupt_vim_wait_for_open()
{
    interrupt_vim_pause();
    if (state_.vim().easy_motion.has_value())
    {
        dropped_easymotion();
    }
}

// Vim の鍵による移動。入力記録を残すか捨てるかは engine が決めている（insert_moved が捨て、
// i a I A の入りは残す）ので、ここは undo の単位を切るだけにする（ARC-004）。`<C-g>U` の後の
// 左右の移動（undo が kept）は切らない（#2128 の段 1）。
void EditorController::perform(const core::VimMoveTo &effect)
{
    if (state_.vim().mode == core::VimMode::insert && effect.undo == core::VimMoveUndo::sealed)
    {
        state_ = state_.with_history(state_.history().sealed());
    }
    move_caret_to(effect.caret, core::SelectionAnchoring::collapse);
}

// 縦は engine の値を置く。横は first_column があればその leftcol を新しいキャレットの窓で
// 画素にして置き（追従は呼ばない）、無ければ今の値を保ってキャレットが見える最小の送りへ
// 1 回寄せる（ADR 0145 の決定 8・9）。横位置が求まらなければ、追従やスクロールの失敗と同じく
// layout_failure_ に記録して描画の失敗の道へ渡す（選択と縦の位置は置いたまま・横は前の値）。
void EditorController::perform(const core::VimNavigate &effect)
{
    const ScrollState before = settled_scroll();
    state_ = state_.with_selection(effect.selection)
                 .with_scroll(ScrollState{effect.first_visible, before.visible_lines,
                                          effect.first_row, before.horizontal});
    state_ = state_.with_history(state_.history().sealed());
    const auto caret = core::TextCaret{state_.text().position_of(state_.selection().caret),
                                       state_.caret_affinity()};
    // `scrolloff` の余白は追従と同じ 1 本の計算で縦だけに効かせる。`zt` `zb` は余白の分だけ
    // 戻り、Ctrl-d / Ctrl-u は余白の外のキャレットを動かさない（#1041・ADR 0019 の追補）。
    // Ctrl-e Ctrl-y と、キャレットの動かない 1 画面の送りの FAIL は engine の先頭のまま（kept・
    // Vim の VALID_TOPLINE・追補 #1232 / #1362）。キャレットの動いた FAIL は余白の追従を掛けず、
    // Vim の update_topline の写しだけを頼む（updated・VISUAL も鍵の終わりの寄せを通らないので
    // ここで頼む・#1362）。
    if (effect.topline == core::VimToplineSettle::updated)
    {
        follow_caret();
    }
    if (state_.settings().scrolloff > 0 &&
        effect.topline == core::VimToplineSettle::margin_followed)
    {
        const auto kept = visual_view().followed(caret, core::ScrollFollow::minimal,
                                                 detail::scroll_extent_for(state_.mode()));
        if (!kept)
        {
            layout_failure_ = kept.error();
            return;
        }
        auto margin = state_.scroll();
        margin.first_visible = kept.value().first_visible;
        margin.first_row = kept.value().first_row;
        state_ = state_.with_scroll(margin);
    }
    auto view = visual_view();
    const auto horizontal =
        effect.first_column.has_value()
            ? view.horizontal_of_column(caret.position.line, effect.first_column.value())
            : view.followed_horizontal(caret);
    if (!horizontal)
    {
        layout_failure_ = horizontal.error();
        return;
    }
    auto scroll = state_.scroll();
    scroll.horizontal = horizontal.value();
    state_ = state_.with_scroll(scroll);
}

// VISUAL の選択（決定 3）。engine が決めた両端をそのまま置く。範囲にするのは表示と操作の側。
void EditorController::perform(const core::VimSelect &effect)
{
    state_ = state_.with_selection(effect.selection);
    follow_caret();
}

void EditorController::perform(const core::VimRemoveRange &effect)
{
    replace(effect.range, std::string_view{}, vim_boundary());
}

void EditorController::perform(const core::VimRemoveLines &effect)
{
    replace(effect.range, std::string_view{}, core::EditBoundary::separate);
    // 行を消したあとの Vim のキャレットは、その位置に来た行の最初の非空白。
    move_caret_to(core::vim_first_non_blank(state_.text(), effect.range.begin),
                  core::SelectionAnchoring::collapse);
}

void EditorController::perform(const core::VimInsertString &effect)
{
    replace(core::selection_range(state_.selection()), effect.utf8, vim_boundary());
}

void EditorController::perform(const core::VimNewLine &)
{
    replace(core::selection_range(state_.selection()), core::newline_of(state_.line_ending()),
            vim_boundary());
}

// p/P・o/O・Esc時の反復を同じ改行変換とreplaceへ流す（ADR 0028）。
void EditorController::perform(const core::VimInsertAt &effect)
{
    const std::string_view newline = core::newline_of(state_.line_ending());
    replace(core::OffsetRange{effect.at, effect.at}, with_document_newlines(effect.utf8, newline),
            effect.boundary);
    move_caret_to(
        core::document_caret_after(effect.at, effect.utf8, effect.caret, state_.line_ending()),
        core::SelectionAnchoring::collapse);
}

void EditorController::perform(const core::VimReplaceRange &effect)
{
    const std::string_view newline = core::newline_of(state_.line_ending());
    replace(effect.range, with_document_newlines(effect.utf8, newline), effect.boundary,
            effect.lines);
    move_caret_to(core::document_caret_after(effect.range.begin, effect.utf8, effect.caret,
                                             state_.line_ending()),
                  core::SelectionAnchoring::collapse);
    // engine が `'.` を添えた置き換え（`:sort`・#2435）は VimReplaceBlock と同じに置き直す。
    if (effect.last_change.has_value())
    {
        record_last_change(effect.last_change.value());
    }
}

// 矩形の編集（ADR 0035 の決定 3）と Ex の行の命令。行ごとの置き換えを、上の行から下の行までを
// 覆う 1 つの置き換えに畳んで履歴に積む（Edit が 1 つになり、矩形全体が undo 1 単位・固定 Vim も
// 1 回の `u` で戻す・実測）。改行は文書の形へ直す。マークは畳んだ Edit でなく行ごとの置き換えで
// 直し（Vim の矩形のオペレータは mark_adjust を呼ばない・#1361）、もう 1 つの枠も行ごとに写す
// （#2243）。`u` と `Ctrl-r` のもう 1 つの枠も同じ列で写す（マークは改行の無い列なら動かさず、改行
// のある列は畳んだ Edit・ADR 0148 の 2026-12-17 の追補の 6）。操作中の枠の窓の先頭の行番号は動かさ
// ない（unmoved・Vim の mark_adjust は操作中の窓の topline を直さない・fixture
// ex-global-d-above-the-top-keeps-the-top-line-number と
// ex-global-s-break-above-the-top-keeps-the-top-line-number が縛り、kept にすると両方落ちる）。
void EditorController::apply_block(const std::vector<core::VimBlockEdit> &edits, core::Offset caret,
                                   core::EditBoundary boundary)
{
    apply_pieces(document_pieces(edits), caret, boundary, core::PiecesTop::unmoved);
}

std::vector<core::VimBlockEdit>
EditorController::document_pieces(const std::vector<core::VimBlockEdit> &edits) const
{
    const std::string_view newline = core::newline_of(state_.line_ending());
    std::vector<core::VimBlockEdit> pieces;
    pieces.reserve(edits.size());
    for (const core::VimBlockEdit &edit : edits)
    {
        pieces.push_back(
            core::VimBlockEdit{edit.range, with_document_newlines(edit.utf8, newline)});
    }
    return pieces;
}

// 矩形の `c` と `A` の入口は INSERT へ入る鍵なので、消した・埋めた編集に打つ本文が畳まれる
// （vim_boundary が absorb・ADR 0035 の追補 #1042）。
void EditorController::perform(const core::VimRemoveBlock &effect)
{
    apply_block(effect.edits, effect.caret, vim_boundary());
}

// engine が `'.` の位置を添えた効果（Ex の `:s` `:d` `:g`・Vim は命令ごとに changed_lines
// を呼ぶ）は、 畳んだ Edit が置いた `'.` と変更の列の最後の位置を、その位置で置き直す（同じ undo
// の単位の続きの 変更として vim_change_recorded に渡す・#1654）。
void EditorController::perform(const core::VimReplaceBlock &effect)
{
    apply_block(effect.edits, effect.caret, vim_boundary());
    if (!effect.last_change.has_value() || effect.edits.empty())
    {
        return;
    }
    record_last_change(effect.last_change.value());
}

// engine が添えた `'.` を、畳んだ Edit が置いた `'.` と変更の列の最後の位置の代わりに置く（同じ
// undo の単位の続きの変更として vim_change_recorded に渡す・#1654）。
void EditorController::record_last_change(const core::VimMarkPosition &at)
{
    auto marks = state_.vim_marks();
    marks.last_change = at;
    marks = core::vim_change_recorded(marks, at, false);
    state_ = state_.with_vim_marks(std::move(marks));
}

// 矩形の貼付は単位を切り、矩形の INSERT の Esc は 1 行目の INSERT の単位に畳む（ADR 0035 の追補
// #1042）。
void EditorController::perform(const core::VimInsertBlock &effect)
{
    switch (effect.boundary)
    {
    case core::EditBoundary::absorb:
        fold_block_into_insert(effect.edits, effect.caret);
        return;
    case core::EditBoundary::coalesce:
    case core::EditBoundary::separate:
        break;
    }
    apply_block(effect.edits, effect.caret, core::EditBoundary::separate);
}

// 矩形の INSERT の Esc が残りの行へ写した本文を、1 行目に打った INSERT の単位（履歴のいちばん上）と
// 1 つの Edit に畳む（固定 Vim も 1 回の `u` で全行を戻す・実測）。畳んだ Edit は単位の頭から、
// 写した最後の行の終わりまでを覆い、戻り先は単位の戻り先（打ち始めた所・`c` は矩形の左上）のまま。
void EditorController::fold_block_into_insert(const std::vector<core::VimBlockEdit> &edits,
                                              core::Offset caret)
{
    const auto unit = state_.history().undo();
    if (edits.empty() || !unit.has_value() ||
        edits.front().range.begin.value < unit.value().at.value)
    {
        apply_block(edits, caret, core::EditBoundary::separate);
        return;
    }
    const core::Edit &open = unit.value();
    const core::EditHistory before = state_.history().undone();
    const std::size_t typed_end = open.at.value + open.inserted.size();
    const std::size_t untouched =
        state_.text().size_bytes() - std::max(typed_end, edits.back().range.end.value);
    std::string removed = open.removed;
    removed += state_.text().text_range(core::Offset{typed_end},
                                        core::Offset{state_.text().size_bytes() - untouched});
    // 単位はすぐ下で 1 行目の単位と畳み直すので、列の形を持たせない（畳んだ 1 区間と合わない・
    // #2243・#2384）。窓の先頭は動かさない（unmoved の道と同じ replace）。
    const core::FormattedSpan spanned = spanned_pieces(document_pieces(edits), caret);
    replace(spanned.range, spanned.text, core::EditBoundary::separate,
            FormattingPieces{spanned.pieces, std::nullopt});
    move_caret_to(caret, core::SelectionAnchoring::collapse);
    std::string inserted =
        state_.text().text_range(open.at, core::Offset{state_.text().size_bytes() - untouched});
    const std::size_t replaced = state_.history().content_position();
    const core::EditHistory folded =
        before.pushed(core::Edit{open.at, std::move(removed), std::move(inserted), open.restore},
                      core::EditBoundary::separate);
    // 1 行目を打った直後の Ctrl+S の保存時点は外した単位の位置を指し、置き換えた単位と同じ数に
    // なる（ファイルは写す前の本文）。再生の畳みと同じ 1 本で写す（#1672）。
    state_ = state_.with_history(folded).with_document(after_units_folded(
        state_.document(), before.content_position(), replaced, folded.content_position()));
}

// `.`（ADR 0030 の決定 7）。前後で履歴を閉じるので、再生した命令が 1 つの undo 単位になる。
// VISUAL の記録なら、鍵を流す前に core が決めた範囲を VimSelect と同じ写しで置く
// （ADR 0033 の決定 4。engine が mode を VISUAL にしてあるので、ここは選択だけを置く）。
//
// `@` も同じ効果で来る（ADR 0046 の決定 3・4）。再生の鍵は 1 本の列に積んで先頭から流す。
// 再生の中で `@` や `.` がまた VimReplay を返したら、その鍵を列の先頭へ差し込む（Vim が
// レジスタの中身を先読みの頭へ入れるのと同じ順）。流している鍵が閉じた失敗で終わったら列の
// 残りをすべて捨てる（Vim の「エラーで残りの打鍵を捨てる」）。差し込みの深さが上限を超えたら
// 何も差し込まずに残りを捨てる。入れ子を C++ の呼び出しの深さにしないので、深い再帰でも
// スタックを食わない。`[count]@a` は 1 周ずつ積む（#1341・queue_replay）。
void EditorController::perform(const core::VimReplay &effect)
{
    // INSERT の `<C-r>.`（#769）は打ち直しの鍵を INSERT の中で流す。Vim では同じ挿入の 1 単位の
    // ままなので、履歴を閉じず、畳みもしない（undo は挿入を丸ごと戻す・実測）。
    const bool typing = !replay_depth_.has_value() && state_.vim().mode == core::VimMode::insert;
    if (!typing)
    {
        state_ = state_.with_history(state_.history().sealed());
    }
    if (effect.reselect.has_value())
    {
        state_ = state_.with_selection(core::vim_visual_reselect(
            state_.vim_text(), state_.selection().caret, effect.reselect.value()));
        follow_caret();
    }
    if (replay_depth_.has_value())
    {
        queue_replay(effect, replay_depth_.value() + 1);
        return;
    }
    replay_history_ = state_.history();
    replay_text_ = state_.text();
    replay_undone_ = false;
    replay_save_unsure_ = false;
    vim_top_kept_ = false;
    replay_steps_ = 0;
    dropped_replay();
    queue_replay(effect, 1U);
    // 表は再生を始めるときに 1 回だけ見る（表が空なら鍵ごとに表を見ない・#1312）。
    if (key_map_.mappings.empty())
    {
        replayed_plain_queue();
    }
    else
    {
        replayed_mapped_queue();
    }
    replay_depth_ = std::nullopt;
    if (!typing)
    {
        close_replayed_unit();
    }
    replay_history_ = std::nullopt;
    replay_text_ = std::nullopt;
    // 再生の中の印は再生の終わりで倒す（再生の外の保存に残さない・#1672）。
    replay_undone_ = false;
    replay_save_unsure_ = false;
    if (!typing)
    {
        state_ = state_.with_history(state_.history().sealed());
    }
}

std::size_t EditorController::replay_waits() const noexcept
{
    return replay_waits_;
}

std::size_t EditorController::replay_rounds() const noexcept
{
    return replay_round_count_;
}

void EditorController::limit_replay_keys(std::size_t limit) noexcept
{
    replay_key_limit_ = limit;
}

void EditorController::replayed_plain_queue()
{
    while (!replay_queue_.empty() && replay_step_allowed())
    {
        const core::VimKey key = replay_queue_.front();
        const ReplayLevel level = replay_levels_.front();
        replay_depth_ = level.depth;
        replay_queue_.pop_front();
        replay_levels_.pop_front();
        if (level.round_end)
        {
            next_replay_round();
        }
        const auto failure = deliver_vim_key(key);
        if (failure.has_value())
        {
            replay_failure_ = failure;
            dropped_replay();
        }
    }
}

// `@` の鍵は流す時点の表で引く（Vim の do_execreg は REMAP_YES・ADR 0176 の追補 33・#1312）。
// 待ちは再生の中だけで持ち、列が尽きたらタイマーを待たずに流す。失敗した鍵で列も待ちも捨てる。
void EditorController::replayed_mapped_queue()
{
    while ((!replay_queue_.empty() || !replay_pending_.empty()) && replay_step_allowed())
    {
        const auto failure = replay_queue_.empty() ? flushed_replay() : replayed_front();
        if (failure.has_value())
        {
            replay_failure_ = failure;
            dropped_replay();
        }
    }
}

// `.` の鍵は替えた後の鍵なので引かない（Vim の start_redo は REMAP_NONE）。前に `@` の鍵が
// 待っていれば先に流す。
std::optional<core::VimRepeatFailure> EditorController::replayed_front()
{
    const core::VimKey key = replay_queue_.front();
    const ReplayLevel level = replay_levels_.front();
    replay_depth_ = level.depth;
    replay_queue_.pop_front();
    replay_levels_.pop_front();
    if (level.round_end)
    {
        next_replay_round();
    }
    switch (level.kind)
    {
    case core::VimReplayKind::repeat:
        if (!replay_pending_.empty())
        {
            requeued(std::span<const core::VimKey>{&key, 1U}, level.kind);
            return flushed_replay();
        }
        return deliver_vim_key(key);
    case core::VimReplayKind::macro:
        return replayed_macro_key(key);
    }
    std::unreachable();
}

std::optional<core::VimRepeatFailure> EditorController::replayed_macro_key(const core::VimKey &key)
{
    const auto mode = key_map_mode(replay_pending_.empty() ? key : replay_pending_.front());
    if (!mode.has_value())
    {
        if (replay_pending_.empty())
        {
            return deliver_vim_key(key);
        }
        requeued(std::span<const core::VimKey>{&key, 1U}, core::VimReplayKind::macro);
        return flushed_replay();
    }
    auto step = core::key_map_step(key_map_, mode.value(), replay_pending_, key);
    return std::visit([this, &key](auto &&value)
                      { return this->replayed_step(std::move(value), key); }, std::move(step));
}

std::optional<core::VimRepeatFailure> EditorController::replayed_step(core::KeyMapPass /*pass*/,
                                                                      const core::VimKey &key)
{
    return deliver_vim_key(key);
}

std::optional<core::VimRepeatFailure>
EditorController::replayed_step(core::KeyMapPending /*pending*/, const core::VimKey &key)
{
    replay_pending_.push_back(key);
    ++replay_waits_;
    return std::nullopt;
}

std::optional<core::VimRepeatFailure> EditorController::replayed_step(core::KeyMapEmit emitted,
                                                                      const core::VimKey &key)
{
    std::vector<core::VimKey> typed = std::exchange(replay_pending_, {});
    typed.push_back(key);
    return replayed_unit(emitted, typed);
}

std::optional<core::VimRepeatFailure>
EditorController::replayed_unit(const core::KeyMapEmit &emitted,
                                std::span<const core::VimKey> typed)
{
    requeued(typed.subspan(emitted.reads.front()), core::VimReplayKind::macro);
    const std::span<const core::VimKey> keys{emitted.keys};
    const std::size_t remap = emitted.remaps.front();
    return delivered_unit(keys.first(remap), keys.subspan(remap, emitted.ends.front() - remap));
}

std::optional<core::VimRepeatFailure> EditorController::flushed_replay()
{
    const std::vector<core::VimKey> waited = std::exchange(replay_pending_, {});
    const auto mode = key_map_mode(waited.front());
    if (!mode.has_value())
    {
        requeued(std::span<const core::VimKey>{waited}.subspan(1), core::VimReplayKind::macro);
        return deliver_vim_key(waited.front());
    }
    return replayed_unit(core::key_map_flush(key_map_, mode.value(), waited), waited);
}

void EditorController::requeued(std::span<const core::VimKey> keys, core::VimReplayKind kind)
{
    replay_queue_.insert(replay_queue_.begin(), keys.begin(), keys.end());
    replay_levels_.insert(
        replay_levels_.begin(), keys.size(),
        ReplayLevel{static_cast<std::uint32_t>(replay_depth_.value_or(1U)), kind});
}

void EditorController::close_replayed_unit()
{
    if (!replay_history_.has_value() || !replay_text_.has_value())
    {
        return;
    }
    merge_replayed_edits(replay_history_.value(), replay_text_.value());
}

void EditorController::reopen_replayed_unit()
{
    if (!replay_history_.has_value())
    {
        return;
    }
    replay_history_ = state_.history();
    replay_text_ = state_.text();
    replay_undone_ = false;
    replay_save_unsure_ = false;
}

void EditorController::queue_replay(const core::VimReplay &effect, std::size_t depth)
{
    if (depth > core::vim_replay_depth_limit)
    {
        dropped_replay();
        state_ = state_.with_command_message(
            core::DisplayText::parse("E132: Macro depth is higher than 100").value());
        return;
    }
    const ReplayLevel level{static_cast<std::uint32_t>(depth), effect.kind};
    // `<C-o>@a` は全部の周の後に `i` を流す（Vim の put_reedit_in_typebuf・ADR 0182 の決定
    // 7）。周の 鍵は列の頭へ積むので、先に積んだ `i`
    // はいつも最後の周の後ろに残る。失敗で列を捨てれば一緒に 捨てる。
    if (effect.insert_after)
    {
        replay_queue_.push_front(core::VimKey{core::VimCharacter{U'i'}});
        replay_levels_.push_front(level);
    }
    const bool more = effect.rounds > 1U && !effect.keys.empty();
    if (more)
    {
        replay_rounds_.push_back(
            ReplayRounds{effect.keys, effect.rounds - 1U, level.depth, effect.kind});
    }
    queued_round(effect.keys, level, more);
}

void EditorController::queued_round(std::span<const core::VimKey> keys, ReplayLevel level,
                                    bool more)
{
    replay_queue_.insert(replay_queue_.begin(), keys.begin(), keys.end());
    replay_levels_.insert(replay_levels_.begin(), keys.size(), level);
    if (more)
    {
        replay_levels_.at(keys.size() - 1U).round_end = true;
    }
    ++replay_round_count_;
}

// 流している鍵が周の最後なら、鍵を流す前に次の周を頭へ積む。鍵が差し込む入れ子の再生はさらに
// その前に入るので、順は回数ぶん繋いだ列と同じ（Vim の nv_at は周ごとに do_execreg を呼ぶ）。
void EditorController::next_replay_round()
{
    ReplayRounds &top = replay_rounds_.back();
    --top.remaining;
    const bool more = top.remaining > 0U;
    queued_round(top.keys, ReplayLevel{top.depth, top.kind}, more);
    if (!more)
    {
        replay_rounds_.pop_back();
    }
}

void EditorController::dropped_replay()
{
    replay_queue_.clear();
    replay_levels_.clear();
    replay_pending_.clear();
    replay_rounds_.clear();
}

// 流す歩を数えるのは、列の頭を取り出す 2 本のループの 1 か所（#1351・施主決定 D75）。表が空なら
// 歩は鍵 1 つ、表に行があれば列から取り出す 1 回か待ちを流す 1 回（待ちから列へ戻した鍵は取り出す
// たびに数える）。入れ子の再生の鍵も、まだ積んでいない周の鍵も、いちばん外の 1 つの数に入る。
// 上限に達した後に流す歩が残っていれば、残りを捨てて 1 行知らせる（失敗にはしない・鳴らさない）。
bool EditorController::replay_step_allowed()
{
    if (replay_steps_ < replay_key_limit_)
    {
        ++replay_steps_;
        return true;
    }
    dropped_replay();
    // 再生を鍵の数の上限で止めた知らせ（#1351・施主決定 D75）。数は core::vim_replay_key_limit
    // から桁区切りつきで差し込む（今の日本語の文の `100,000`）。
    state_ = state_.with_command_message(
        ui_notice(core::UiMessage::notice_replay_limit,
                  {core::grouped_decimal_text(core::vim_replay_key_limit)}));
    return false;
}

// 再生は命令ごとに編集を積むが、`[count]@a` と `.` の全体を 1 回の `u` で戻すのが Vim と同じ
// （ADR 0046 の決定 3・Issue #176 の probe で実測）。履歴の 1 単位は連続した 1 つの Edit なので、
// 2 つ以上積んだときは、再生の前後の本文の違う所をまとめて覆う 1 つの Edit に置き換える
// （矩形の編集を 1 つの範囲の置換にする apply_block と同じ考え方）。
// 再生の中の `:w` は畳む前の位置で保存時点を覚えるので、畳んだ履歴の同じ本文の位置へ写す
// （after_units_folded・#1672）。写さないと、畳んだ位置がファイルに無い本文と同じ数になり得る。
void EditorController::merge_replayed_edits(const core::EditHistory &before,
                                            const core::TextBuffer &text)
{
    // 畳んだ単位の戻り先は再生が積んだ最初の編集の restore（ADR 0052 の決定 3）。
    const auto first = state_.history().applied(before.position());
    if (state_.history().position() <= before.position() + 1 || !first.has_value())
    {
        return;
    }
    const std::size_t replayed = state_.history().content_position();
    const auto edit = covering_edit(text.text(), state_.text().text(), first.value().restore);
    const core::EditHistory folded = edit.has_value()
                                         ? before.pushed(edit.value(), core::EditBoundary::separate)
                                         : before.sealed();
    const auto kept =
        replay_save_unsure_ ? std::nullopt : std::optional<std::size_t>{before.content_position()};
    state_ = state_.with_history(folded).with_document(
        after_units_folded(state_.document(), kept, replayed, folded.content_position()));
}

// `:s///c` の 1 歩（ADR 0168 の決定 6・段 2a）。置く当たりは矩形と同じ apply_block で写し（`y` の
// たびに置いた本文が見え、使う人は見てから次を答える）、問いを開くか続けるなら入力行の問いを
// 置き直し、終えるなら閉じて、置いた分を問いを開いたときの履歴の上の 1 つの undo の単位に畳む。
void EditorController::perform(const core::VimConfirmSubstitute &effect)
{
    const SubstituteQuestion *open = substitute_question();
    const bool opened = open != nullptr;
    SubstituteQuestion question = opened ? *open
                                         : SubstituteQuestion{core::SubstituteConfirmation{},
                                                              state_.history(), state_.text()};
    apply_block(effect.edits, effect.caret, core::EditBoundary::separate);
    if (effect.asking.has_value())
    {
        question.confirmation = effect.asking.value();
        state_ = state_.with_command_input(CommandInput{std::move(question)});
        return;
    }
    if (opened)
    {
        close_command_input();
    }
    if (effect.restore.has_value())
    {
        merge_question_edits(question, effect.restore.value());
    }
}

// 問いの間に積んだ単位を、問いを開いたときの履歴の上の 1 つの Edit に置き換える（undo 1 回で全部
// 戻る・途中で止めても 1 単位・ADR 0168 の決定 6）。戻り先は engine が Vim の uh_cursor の規則で
// 決めた restore（ADR 0052 の決定 3 の畳み方は再生と同じ）。積んでいなければ何もしない。
void EditorController::merge_question_edits(const SubstituteQuestion &question,
                                            core::Offset restore)
{
    if (state_.history().position() <= question.history.position())
    {
        return;
    }
    // 問いは意図をまたぐので、途中の改訂番号は自動退避の帳面と LSP の版に見えている。畳んだ
    // 履歴は今の値より大きくする（ADR 0137 の決定 2・ADR 0168 の段 2a の追補 14）。
    const auto edit = covering_edit(question.text.text(), state_.text().text(), restore);
    const core::EditHistory folded =
        edit.has_value() ? question.history.pushed(edit.value(), core::EditBoundary::separate,
                                                   core::VimChange::changed,
                                                   kept_question_trace(question, edit.value()))
                         : question.history.sealed();
    state_ = state_.with_history(folded.revised_beyond(state_.history().revision()));
}

// 問いの間に置いたのが 1 単位だけで、畳んだ Edit がその単位の Edit と同じなら、その単位の列の形
// （#2384 のレビュー 1）。畳み直しても同じ単位なので、`u` `Ctrl-r` は今までどおり列で写す。ほかは空
// （2 単位以上をつなぐのは #2364 の段 2）。
std::shared_ptr<const core::EditTrace>
EditorController::kept_question_trace(const SubstituteQuestion &question,
                                      const core::Edit &covering) const
{
    const core::EditHistory &history = state_.history();
    const auto placed = history.undo();
    if (history.position() != question.history.position() + 1 || !placed.has_value() ||
        !(placed.value() == covering))
    {
        return nullptr;
    }
    return history.undo_trace();
}

// Vim の u は戻した単位が覚えた戻り先（最初の編集の瞬間のキャレット）へ置き、行末の 1 つ先などの
// 寄せは step_vim の最後の settle_vim_caret に任せる（ADR 0052 の決定 4）。回数は 1 単位ずつ戻し、
// 履歴の端で止まる（余った回数は回さない・ADR 0181 の追補）。
void EditorController::perform(const core::VimUndo &effect)
{
    for (std::size_t left = effect.count; left > 0; --left)
    {
        const auto edit = state_.history().undo();
        if (!edit.has_value())
        {
            return;
        }
        undo_edit();
        note_vim_undone(edit.value());
        move_caret_to(edit.value().restore, core::SelectionAnchoring::collapse);
    }
}

// Vim の Ctrl-r は同じ戻り先の行とバイトの桁を、やり直した後の本文の同じ行と桁へ写す（ADR 0052 の
// 決定 5）。回数は VimUndo と同じ。
void EditorController::perform(const core::VimRedo &effect)
{
    for (std::size_t left = effect.count; left > 0; --left)
    {
        const auto edit = state_.history().redo();
        if (!edit.has_value())
        {
            return;
        }
        const core::TextBuffer before = state_.text();
        redo_edit();
        note_vim_undone(edit.value());
        move_caret_to(core::vim_same_line_and_column(before, edit.value().restore, state_.text()),
                      core::SelectionAnchoring::collapse);
    }
}

// Vim の u_undoredo は単位を書き戻して changed_lines(top + 1, 0, ...) を呼ぶ（u_save を呼ばない
// ので engine の印は立たない）。engine の効果は「戻せ」だけで、戻した行は controller が履歴から
// 知るので、戻した編集の行の行頭を changed_* の位置として覚える（#1374）。Vim がこれを呼ぶときの
// カーソルは戻す前の位置だが、比べるのは戻した後のキャレット（u はほぼいつもカーソルの行を
// 動かすので、行が変わった側で落ちる）。
void EditorController::note_vim_undone(const core::Edit &edit)
{
    const core::TextPosition undone{state_.text().line_containing(edit.at), core::Column{1}};
    if (!vim_changed_from_.has_value() ||
        undone.line.value < vim_changed_from_.value().line.value ||
        (undone.line == vim_changed_from_.value().line &&
         undone.column.value < vim_changed_from_.value().column.value))
    {
        vim_changed_from_ = undone;
    }
}

void EditorController::perform(const core::VimSwitchTab &effect)
{
    accept(SwitchTab{effect.index});
}

// `Ctrl-w c`。engine の歩は失敗のまま返り、断らず、再生の中でタブを閉じる頼みも立てなかった
// ときだけ成功に読み替える（`ZZ` と同じ・`:close` の行を流したときと同じ打ち切り・#2535）。
void EditorController::close_by_window_key()
{
    const std::size_t refusals = refusals_;
    const bool requested = window_request_pending();
    close_operated_pane_or_tab();
    vim_effect_landed_ = !request_cuts_replay(refusals, requested);
}

// Vim の `Ctrl-w` は枠の鍵と同じ意図へ（ADR 0148 の決定 6・7）。2 枠なので隣は 1 つで、
// `h j k l` も `w` と同じく隣へ移る。`c` `q` は操作中の枠を閉じる（移ってからもう 1 つの枠を
// 閉じる）。1 枠では移る・`q` は何もせず、`c` は `:close` と同じくタブを閉じるか E444 で断る
// （#2535）。`o` はもう 1 つの枠を閉じる。
void EditorController::perform(const core::VimWindowCommand &command)
{
    switch (command)
    {
    case core::VimWindowCommand::split_horizontal:
        accept(SplitPane{core::SplitLayout::horizontal});
        return;
    case core::VimWindowCommand::split_vertical:
        accept(SplitPane{core::SplitLayout::vertical});
        return;
    case core::VimWindowCommand::next:
    case core::VimWindowCommand::left:
    case core::VimWindowCommand::down:
    case core::VimWindowCommand::up:
    case core::VimWindowCommand::right:
        accept(SwitchPane{});
        return;
    case core::VimWindowCommand::close:
        close_by_window_key();
        return;
    case core::VimWindowCommand::quit:
        close_operated_pane_if_split();
        return;
    case core::VimWindowCommand::only:
        accept(ClosePane{});
        return;
    case core::VimWindowCommand::new_pane:
        split_pane_with(core::SplitLayout::horizontal, std::nullopt, true);
        return;
    case core::VimWindowCommand::exchange:
        exchange_panes();
        return;
    }
    std::unreachable();
}

// 枠の大きさの鍵（ADR 0148 の 2026-11-22 の追補の決定 4）。1 枠では何もしない。
void EditorController::perform(const core::PaneSizing &sizing)
{
    resize_pane(sizing);
}

std::expected<core::VimStep, TextLayoutFailure>
EditorController::measured_vim_step(const VimStepSource &source)
{
    note_follow_before_key();
    std::vector<core::VimLineRows> rows;
    std::vector<core::VimRowSpan> spans;
    // 表示領域は engine が求めたときだけ渡す（ADR 0129 の決定 2）。追従を解決するのはその時だけ。
    // engine に渡す本文は Vim のモードが見る本文（eol の文書は最後の改行を除く・ADR 0188 の決定
    // 2）。 入口はここの 1 か所で、engine の位置は本文の位置と同じ。
    core::VimEditorView view{
        state_.vim_text(), state_.selection(), std::nullopt,
        replay_depth_.has_value() ? core::VimKeySource::replayed : unit_source_,
        core::VimTabs{
            state_.active_tab(), state_.tab_count(),
            core::tab_recency_walked(state_.recency(), state_.active_tab(), core::TabStep::next)},
        // 格子は常に折り返す（ADR 0140 の決定 7）。wrap off の text 形は無効のまま（gj gk は j k・
        // ADR 0145 の決定 4）。横送りの row_request は有効か否かに関わらず答える。
        // 格子の画面移動は画面行の単位（ADR 0144 の決定 5）。text の形は wrap でも論理行のまま。
        // 1 画面行の升の数は文字組みの問いに答えるときに一緒に置く（決定 10）。
        core::VimLayoutView{vim_rows_layout(), rows,
                            state_.display() == core::DisplayForm::grid ? core::VimScrollUnit::row
                                                                        : core::VimScrollUnit::line,
                            spans}};
    // 文書のマークを貸す（ADR 0152 の決定 2）。この関数の中では状態を変えないので参照は保たれる。
    view.marks = &state_.vim_marks();
    view.search_case = core::search_case(state_.settings());
    view.scroll_margin = state_.settings().scrolloff;
    view.autoindent = state_.settings().autoindent;
    view.indent = state_.vim_indent();
    view.whichwrap = state_.vim_which_wrap_flags();
    view.uncounted_pane_cells = core::vim_uncounted_pane_cells(
        state_.settings().pane_resize_step, state_.settings().pane_resize_step_vim);
    view.empty_text = state_.vim_empty_text();
    view.language = state_.language();
    view.file_name = vim_file_name();
    auto step = engine_step(state_.vim(), view, source);
    // どの要求も同じ 1 歩（鍵か行番号）をもう一度流す。viewport は 1 度渡したら以後も渡したまま。
    // 回数の上限は持たない。同じ問いの立て直しと viewport の二重要求は inconsistent で止まり、
    // 新しい答えは行数 + 画面行の総数 + 1 で尽きる（ADR 0129・ADR 0133 の追補 2026-10-18）。
    while (step.viewport_request || step.layout_request.has_value() || step.row_request.has_value())
    {
        const auto answered = answered_vim_request(step, view, rows, spans);
        if (!answered)
        {
            return std::unexpected(answered.error());
        }
        step = engine_step(state_.vim(), view, source);
    }
    return step;
}

std::expected<void, TextLayoutFailure>
EditorController::answered_vim_request(const core::VimStep &step, core::VimEditorView &view,
                                       std::vector<core::VimLineRows> &rows,
                                       std::vector<core::VimRowSpan> &spans)
{
    if (step.layout_request.has_value() || step.row_request.has_value())
    {
        // 1 画面行の升の数は文字組みの問いに答える所で 1 回だけ置く（ADR 0144 の決定 10）。
        auto text = visual_view();
        view.layout.row_columns = text.row_columns();
        if (step.layout_request.has_value())
        {
            const auto measured = measured_rows(rows, step.layout_request.value(), text);
            view.layout.lines = rows;
            return measured;
        }
        const auto measured = measured_span(spans, step.row_request.value(), text);
        view.layout.spans = spans;
        return measured;
    }
    const auto unasked = vim_viewport_unasked(view.viewport);
    if (!unasked)
    {
        return unasked;
    }
    const auto scroll = settled_scroll();
    // 画面の幅（升）と今の横位置（leftcol）も同じ往復で答える（ADR 0145 の決定 2）。横に送らない
    // 文書では幅 0 で、文字組みを呼ばない。
    auto text = visual_view();
    const auto columns = text.horizontal_columns();
    const auto left =
        columns == 0
            ? std::expected<std::size_t, TextLayoutFailure>{0}
            : text.column_of_horizontal(state_.text().position_of(state_.selection().caret).line,
                                        scroll.horizontal);
    if (!left)
    {
        return std::unexpected(left.error());
    }
    view.viewport = core::VimViewport{scroll.first_visible, scroll.visible_lines, scroll.first_row,
                                      columns, left.value()};
    return {};
}
} // namespace nenenib::application
