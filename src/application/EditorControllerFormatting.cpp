#include "EditorController.hpp"

#include "AutosaveId.hpp"
#include "ClipboardText.hpp"
#include "Edit.hpp"
#include "EditBoundary.hpp"
#include "EditHistory.hpp"
#include "EditMode.hpp"
#include "EditorControllerDetail.hpp"
#include "FormattedSpan.hpp"
#include "FormattedUnit.hpp"
#include "FormattingPieces.hpp"
#include "HistoryDirection.hpp"
#include "JsonNumber.hpp"
#include "JsonValue.hpp"
#include "LanguageAnswers.hpp"
#include "LanguageFormatting.hpp"
#include "LanguageServerDocument.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LspFormatting.hpp"
#include "LspPosition.hpp"
#include "LspPositionJson.hpp"
#include "LspRequestKind.hpp"
#include "LspTextEdit.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PiecesTop.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerAbilities.hpp"
#include "UiMessage.hpp"
#include "UnitPieces.hpp"
#include "VimBlockEdit.hpp"
#include "VimIndent.hpp"
#include "VimMode.hpp"
#include "VimState.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// 整形（#1993・ADR 0191 の決定 7）。操作「文書を整形」「選択範囲を整形」（鍵なし・F1 の一覧）で
// 頼み、答えの `TextEdit[]` を全部を覆う 1 区間に組んで replace を 1 回だけ呼ぶ（1 つの undo の
// 単位・`Edit.restore` は当てる前のキャレット）。頼んだときから文書か revision が変わっていたら
// 当てずに 1 行知らせる。打鍵の道には何も足さない。
namespace nenenib::application
{
namespace
{
// `FormattingOptions`。Vim の字下げの値（窓の記憶・#2088・ADR 0196 の段 1）を渡す。insertSpaces は
// expandtab、tabSize は expandtab なら 1 段の桁（shiftwidth・0 なら tabstop）、そうでなければ
// tabstop （Tab の見た目の幅・今は 8 固定）。
[[nodiscard]] core::JsonValue formatting_options(const core::VimIndent &indent)
{
    const std::size_t size =
        indent.expand_tab ? core::vim_shift_columns(indent) : core::vim_tab_stop;
    core::JsonObject options;
    options.emplace_back("tabSize",
                         core::JsonValue{core::json_integer(static_cast<std::int64_t>(size))});
    options.emplace_back("insertSpaces", core::JsonValue{indent.expand_tab});
    return core::JsonValue{std::move(options)};
}

// whole の [from, from + length) が part と同じか。範囲が whole
// の外なら偽（読む前に長さを確かめる・ 3 回目のレビュー P2）。
[[nodiscard]] bool slice_is(std::string_view whole, std::size_t from,
                            std::string_view part) noexcept
{
    return from <= whole.size() && part.size() <= whole.size() - from &&
           whole.substr(from, part.size()) == part;
}

// 単位の 1 つの編集を本文つきで組む（#2243）。range は編集の前の本文の上の区間、placed は編集の後
// の本文の上の始まりと入れた長さ。
[[nodiscard]] core::VimBlockEdit unit_piece(const core::Edit &edit, core::OffsetRange range,
                                            std::pair<std::size_t, std::size_t> placed,
                                            core::HistoryDirection direction)
{
    const auto [start, length] = placed;
    const std::size_t removed = range.end.value - range.begin.value;
    switch (direction)
    {
    case core::HistoryDirection::redo:
        return core::VimBlockEdit{range, edit.inserted.substr(start - edit.at.value, length)};
    case core::HistoryDirection::undo:
        return core::VimBlockEdit{
            core::OffsetRange{core::Offset{start}, core::Offset{start + length}},
            edit.removed.substr(range.begin.value - edit.at.value, removed)};
    }
    std::unreachable();
}

// 履歴の単位の編集が、脇に残した整形の単位と同じか（3 回目のレビュー P3）。始まり・消した長さ・
// 戻り先が同じで、列の区間の外の本文が removed と inserted で一致し、長さが合う（列は本文を持たない
// ので、区間の中の本文は照らさない・#2243）。どの読みも範囲を確かめてから行う。
[[nodiscard]] bool formatted_unit_fits(const FormattedUnit &unit, const core::Edit &edit)
{
    if (edit.at != unit.at || edit.restore != unit.restore ||
        edit.removed.size() != unit.removed_length)
    {
        return false;
    }
    const std::string_view removed = edit.removed;
    const std::string_view inserted = edit.inserted;
    std::size_t read = 0;
    std::size_t written = 0;
    bool fits = true;
    unit.pieces.each(unit.at,
                     [&](core::OffsetRange range, std::size_t length)
                     {
                         const std::size_t begin = range.begin.value - unit.at.value;
                         const std::size_t end = range.end.value - unit.at.value;
                         fits = fits && read <= begin && end <= removed.size() &&
                                slice_is(inserted, written, removed.substr(read, begin - read)) &&
                                written + (begin - read) + length <= inserted.size();
                         written += (begin - read) + length;
                         read = std::min(end, removed.size());
                     });
    const std::string_view rest = removed.substr(read);
    return fits && slice_is(inserted, written, rest) && written + rest.size() == inserted.size();
}
} // namespace

// 選択範囲の整形で頼む範囲。選択（VISUAL は Vim の規則の範囲・矩形は覆う行の全体）が空なら
// キャレットの行（VS Code と同じ）。
core::OffsetRange EditorController::formatting_range() const
{
    const auto block = block_selection();
    if (block.has_value() && !block.value().lines.empty())
    {
        const core::LineNumber first = block.value().first;
        const core::LineNumber last{first.value + block.value().lines.size() - 1};
        return core::OffsetRange{state_.text().line_start(first), state_.text().line_end(last)};
    }
    const core::OffsetRange range = highlighted_range();
    if (!core::is_empty(range))
    {
        return range;
    }
    const core::LineNumber line = state_.text().line_containing(state_.selection().caret);
    return core::OffsetRange{state_.text().line_start(line), state_.text().line_end(line)};
}

bool EditorController::request_formatting(bool selection)
{
    const auto slot = requestable_slot(selection ? &ServerAbilities::range_formatting
                                                 : &ServerAbilities::formatting);
    if (!slot.has_value())
    {
        return false;
    }
    core::JsonObject document;
    document.emplace_back("uri", core::JsonValue{active_document_of(slot.value()).uri});
    core::JsonObject params;
    params.emplace_back("textDocument", core::JsonValue{std::move(document)});
    params.emplace_back("options", formatting_options(state_.vim_indent()));
    if (selection)
    {
        const core::OffsetRange range = formatting_range();
        const auto encoding = link_of(slot.value()).encoding;
        core::JsonObject placed;
        placed.emplace_back("start", core::lsp_position_json(core::lsp_position_of(
                                         state_.text(), range.begin, encoding)));
        placed.emplace_back("end", core::lsp_position_json(
                                       core::lsp_position_of(state_.text(), range.end, encoding)));
        params.emplace_back("range", core::JsonValue{std::move(placed)});
    }
    send_language_request(slot.value(),
                          selection ? LspRequestKind::range_formatting : LspRequestKind::formatting,
                          core::JsonValue{std::move(params)}, request_context());
    return true;
}

// 入力の途中か（#1997 のレビュー L5・2 回目のレビュー P2・F1）。答えは合図（WorkCompleted）の中で
// 届くので、入力行（Ctrl+P の一覧を含む）・右クリックのメニュー・IME の変換・補完の一覧・設定の
// 画面が開いている間（faces_closed）と、Vim が次の鍵を待っている間（vim_waits_for_key）と、Vim の
// INSERT の間（矩形の `I` `A` の写し・`3i` の回数・`.` の記録は、当てると replace
// の割り込みがどれも 捨てる）は本文を変えない。整形と WorkspaceEdit（名前の変更・#2004・ADR 0194
// の決定 11）が共用する 1 本。
bool EditorController::server_edit_interrupts() const noexcept
{
    // Ctrl+Tab の歩き・Vim の待ちも入力の途中（切り替えと使った順を動かさない・#2011 のレビュー
    // R1）。読みを留める reads_held と同じ user_midway の 1 本で見る（#2241）。全面のプレビューの
    // 間も（頼んでから全面に入った答えは当てない・「編集はできない」ADR 0155 の改訂 17・#2057）。
    if (!faces_closed() || user_midway() || state_.full_preview() != nullptr)
    {
        return true;
    }
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return false;
    case core::EditMode::vim:
        break;
    }
    // INSERT（REPLACE も同じ値で持つ）の間は、矩形の写し・回数・`.` の記録の有無に依らず当てない
    // （3 回目のレビュー P1・頼む前に断る accept(QueryLanguage) と同じ条件）。
    return state_.vim().mode == core::VimMode::insert;
}

// 頼んだ文書がアクティブでないか、改訂番号が頼んだときと違うか（キャレットは問わない）。サーバーの
// 編集を当ててよいかの照合 (a) の 1 本（整形と WorkspaceEdit・#2004・ADR 0194 の決定 4・11）。
bool EditorController::server_edit_stale(const LspRequestContext &asked) const
{
    const LspRequestContext current = request_context();
    return asked.document != current.document || asked.revision != current.revision;
}

// 当てずに知らせる理由（無ければ値なし）。文書か revision が頼んだときと違う・入力の途中・読めない
// 答え（誤りの答え・形の崩れ）。
std::optional<core::UiMessage>
EditorController::formatting_refusal(const LanguageFormatting &answered) const
{
    if (server_edit_stale(answered.context))
    {
        return core::UiMessage::notice_formatting_stale;
    }
    if (server_edit_interrupts())
    {
        return core::UiMessage::notice_formatting_busy;
    }
    if (!answered.edits.has_value())
    {
        return core::UiMessage::notice_formatting_unreadable;
    }
    return std::nullopt;
}

// 届いた整形の答えを 1 回使って消す。当てられなければ理由を 1 行知らせる（formatting_refusal・
// 写せない位置と重なる編集も読めない答え）。空の列と、今の本文と同じ結果は何もしない（undo の単位を
// 積まない）。Vim の VISUAL は NORMAL へ戻す（Vim の `gq` `=` と同じく選択を終える）。
void EditorController::settle_formatting_answer()
{
    LanguageAnswers answers = state_.language_answers();
    if (!answers.formatting.has_value())
    {
        return;
    }
    const LanguageFormatting answered = std::move(answers.formatting).value();
    answers.formatting.reset();
    state_ = state_.with_language_answers(std::move(answers));
    const auto refusal = formatting_refusal(answered);
    if (refusal.has_value())
    {
        state_ = state_.with_command_message(ui_notice(refusal.value()));
        return;
    }
    // 読めない答えは formatting_refusal が断った後なので、ここでは値がある。
    if (!answered.edits.has_value() || answered.edits.value().empty())
    {
        return;
    }
    // newText の改行は貼り付けと同じく本文の改行の形へ揃えてから組む（D19・#1997 のレビュー R2）。
    const std::vector<core::LspTextEdit> edits =
        detail::edits_with_document_newlines(answered.edits.value(), state_.line_ending());
    const auto span =
        core::formatted_span(state_.text(), edits, answered.encoding, state_.selection().caret);
    if (!span.has_value())
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_formatting_unreadable));
        return;
    }
    const core::FormattedSpan &formatted = span.value();
    if (state_.text().text_range(formatted.range.begin, formatted.range.end) == formatted.text)
    {
        return;
    }
    // マーク（`ma`・`''`・`'.`・ジャンプと変更の列）ともう 1 つの枠は、畳んだ 1 区間でなく
    // 編集ごとに直す（FormattingPieces・undo の単位は 1 つのまま・#1997 のレビュー R1）。
    // `u` と `Ctrl-r` も同じ列で直すように、積んだ単位と列を脇に残す（2 回目のレビュー P1）。
    const std::size_t before = state_.history().position();
    replace_by_pieces(formatted.range, formatted.text, core::EditBoundary::separate,
                      formatted.pieces);
    remember_formatted_unit(before, formatted, PiecesTop::kept);
    leave_visual_for_formatting();
    move_caret_to(formatted.caret, core::SelectionAnchoring::collapse);
}

// 整形が積んだ単位を脇に残す（#1997 の 2 回目のレビュー P1）。replace が新しい単位を 1 つ積み、
// その単位が頼んだ区間と本文のままのとき（eol の旗の最後の改行を足し引きしていない）だけ残す。同じ
// 文書の同じ位置かその後ろの古い物は、この単位が積まれた時点で戻せないので外す。
void EditorController::remember_formatted_unit(std::size_t before,
                                               const core::FormattedSpan &formatted, PiecesTop top)
{
    const core::EditHistory &history = state_.history();
    const auto edit = history.applied(before);
    if (history.position() != before + 1 || !edit.has_value() ||
        edit.value().at != formatted.range.begin || edit.value().inserted != formatted.text ||
        edit.value().removed.size() != formatted.range.end.value - formatted.range.begin.value)
    {
        return;
    }
    const AutosaveId document = request_context().document;
    std::erase_if(formatted_units_, [document, before](const FormattedUnit &unit)
                  { return unit.document == document && unit.index >= before; });
    formatted_units_.push_back(FormattedUnit{.document = document,
                                             .index = before,
                                             .at = edit.value().at,
                                             .removed_length = edit.value().removed.size(),
                                             .restore = edit.value().restore,
                                             .pieces = UnitPieces{edit.value().at, formatted.pieces},
                                             .top = top});
}

// 行ごとの編集の列を 1 回の置き換え（undo 1 単位）で写し、マークともう 1 つの枠は編集ごとに直す
// （通常モードの列の編集・行コメント #2150 と字下げの作り直し #2231）。`u` と `Ctrl-r`
// も同じ列で直すよう単位を脇に残す。列は写さずに move する。編集は改行を含まない（記号と字下げ
// だけ）ので、文書の改行の形へ直す所は無い（行の間のバイトは写すだけ）。
void EditorController::apply_edits_per_piece(std::vector<core::VimBlockEdit> edits,
                                             core::Offset caret, core::EditBoundary boundary)
{
    apply_pieces(std::move(edits), caret, boundary, PiecesTop::kept);
}

// 列を 1 回の置き換えで当てる 1 本（apply_edits_per_piece と Vim の apply_block・#2243）。単位を
// 脇に残して `u` と `Ctrl-r` も列で写す。
void EditorController::apply_pieces(std::vector<core::VimBlockEdit> edits, core::Offset caret,
                                    core::EditBoundary boundary, PiecesTop top)
{
    if (edits.empty())
    {
        move_caret_to(caret, core::SelectionAnchoring::collapse);
        return;
    }
    const core::FormattedSpan formatted = spanned_pieces(std::move(edits), caret);
    const std::size_t before = state_.history().position();
    replace_pieces(formatted, boundary, top);
    remember_formatted_unit(before, formatted, top);
    move_caret_to(caret, core::SelectionAnchoring::collapse);
}

// 列（空でない）を覆う 1 つの置き換えの区間と本文（列の間のバイトは今の本文から写す）。
core::FormattedSpan EditorController::spanned_pieces(std::vector<core::VimBlockEdit> edits,
                                                     core::Offset caret) const
{
    core::FormattedSpan formatted{
        core::OffsetRange{edits.front().range.begin, edits.back().range.end}, std::string{}, caret,
        std::move(edits)};
    core::Offset at = formatted.range.begin;
    for (const core::VimBlockEdit &edit : formatted.pieces)
    {
        formatted.text += state_.text().text_range(at, edit.range.begin);
        formatted.text += edit.utf8;
        at = edit.range.end;
    }
    return formatted;
}

// 列の置き換えを当てる。top が kept なら窓の先頭を送る読み（replace_by_pieces）を足し、unmoved
// なら足さない。単位は脇に残さない（呼ぶ側が決める）。
void EditorController::replace_pieces(const core::FormattedSpan &formatted,
                                      core::EditBoundary boundary, PiecesTop top)
{
    switch (top)
    {
    case PiecesTop::kept:
        replace_by_pieces(formatted.range, formatted.text, boundary, formatted.pieces);
        return;
    case PiecesTop::unmoved:
        replace(formatted.range, formatted.text, boundary, FormattingPieces{formatted.pieces});
        return;
    }
    std::unreachable();
}

// 帯から消えたタブ（閉じた・一掃した）の分を脇の表から外す（3 回目のレビュー P3）。意図の終わりに
// 呼ばれ、表が空なら欄を 1 つ読むだけで抜ける。
void EditorController::forget_closed_formatted_units()
{
    if (formatted_units_.empty())
    {
        return;
    }
    const auto &ids = state_.autosave_ids();
    std::erase_if(formatted_units_, [&ids](const FormattedUnit &unit)
                  { return std::ranges::find(ids, unit.document) == ids.end(); });
}

// 履歴の index 番目の単位の編集の列と窓の先頭の扱い（#1997 の 2 回目のレビュー P1）。脇に残した
// 単位と文書・位置・編集が同じときだけ返し、位置が同じで編集が違えば（戻した後に別の単位が積まれた）
// 外す。列の本文は単位の removed と inserted から切る（#2243）。undo は今の本文（編集の後）の上の
// 逆向きの列: 各編集の後の区間 [始まり + 手前の差の和, + 入れた長さ) を編集の前の本文で置き換える。
// redo は編集の前の本文の上の列のまま。
std::optional<std::pair<std::vector<core::VimBlockEdit>, PiecesTop>>
EditorController::formatted_pieces_at(std::size_t index, const core::Edit &edit,
                                      core::HistoryDirection direction)
{
    if (formatted_units_.empty())
    {
        return std::nullopt;
    }
    const AutosaveId document = request_context().document;
    const auto found =
        std::ranges::find_if(formatted_units_, [document, index](const auto &unit)
                             { return unit.document == document && unit.index == index; });
    if (found == formatted_units_.end())
    {
        return std::nullopt;
    }
    if (!formatted_unit_fits(*found, edit))
    {
        formatted_units_.erase(found);
        return std::nullopt;
    }
    std::vector<core::VimBlockEdit> pieces;
    std::size_t removed_before = 0;
    std::size_t added_before = 0;
    found->pieces.each(
        found->at,
        [&](core::OffsetRange range, std::size_t length)
        {
            const std::size_t removed = range.end.value - range.begin.value;
            const std::size_t placed = range.begin.value - removed_before + added_before;
            pieces.push_back(unit_piece(edit, range, std::pair{placed, length}, direction));
            removed_before += removed;
            added_before += length;
        });
    return std::pair{std::move(pieces), found->top};
}

// Vim の VISUAL を NORMAL へ戻す（整形の答えを当てた後だけ）。NORMAL のキャレットの寄せは意図の
// 入口の終わりの keep_vim_character が 1 回だけ行う。
void EditorController::leave_visual_for_formatting()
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
    case core::VimMode::normal:
    case core::VimMode::insert:
        return;
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        break;
    }
    core::VimState vim = state_.vim();
    vim.mode = core::VimMode::normal;
    state_ = state_.with_vim(std::move(vim));
}
} // namespace nenenib::application
