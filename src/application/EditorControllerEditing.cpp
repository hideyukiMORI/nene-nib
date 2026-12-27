#include "CompletionEdits.hpp"
#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"
#include "FormattingPieces.hpp"
#include "PaneView.hpp"
#include "PiecesTop.hpp"
#include "ReloadedBytes.hpp"
#include "ScrollState.hpp"
#include "TextPosition.hpp"
#include "UnitTrace.hpp"

#include "CaretMove.hpp"
#include "ClipboardText.hpp"
#include "DateTimeText.hpp"
#include "DeleteDirection.hpp"
#include "DeleteUnit.hpp"
#include "DisplayInquiry.hpp"
#include "DisplayText.hpp"
#include "Edit.hpp"
#include "EditAdjust.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "EmmetExpand.hpp"
#include "EmmetExpansion.hpp"
#include "EmmetExtract.hpp"
#include "EmmetRender.hpp"
#include "EmmetRequest.hpp"
#include "EmmetTab.hpp"
#include "EmmetTabClaim.hpp"
#include "EmmetTabRequest.hpp"
#include "EmmetWrap.hpp"
#include "FeatureCosts.hpp"
#include "GiantLineWindow.hpp"
#include "HtmlToMarkdown.hpp"
#include "KeyMap.hpp"
#include "KeyMapPass.hpp"
#include "Language.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LspLanguageId.hpp"
#include "LspSnippetStop.hpp"
#include "MarkupPlace.hpp"
#include "OrdinaryCharacterBoundary.hpp"
#include "OrdinaryWordBoundary.hpp"
#include "PaneOffsets.hpp"
#include "PasteKind.hpp"
#include "ScopedValue.hpp"
#include "Selection.hpp"
#include "SplitExtent.hpp"
#include "TypingSoundCue.hpp"
#include "UiMessage.hpp"
#include "Utf8.hpp"
#include "VimBlockRange.hpp"
#include "VimCaret.hpp"
#include "VimCharacter.hpp"
#include "VimIndent.hpp"
#include "VimJumpLists.hpp"
#include "VimKey.hpp"
#include "VimLineMarks.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarks.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VisualPosition.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
using detail::with_document_newlines;

namespace
{
constexpr std::size_t single_page_line = 1;

// Vim の NORMAL に選択は無いので、クリックと Ctrl+矢印は Shift ごと畳む
// （SelectEditMode{vim} が選択を畳むのと同じ理屈・ADR 0012 の決定 10）。
[[nodiscard]] core::SelectionAnchoring anchoring_in(core::EditMode mode,
                                                    core::SelectionAnchoring anchoring) noexcept
{
    switch (mode)
    {
    case core::EditMode::vim:
        return core::SelectionAnchoring::collapse;
    case core::EditMode::ordinary:
        return anchoring;
    }
    std::unreachable();
}

// 通常モードで選択があるときの Shift なしの移動の起点（Windows の標準・施主決定 D82・#1393・
// ADR 0009 の追補）。← ↑ Home PgUp は選択の先頭、→ ↓ End PgDn は選択の末尾から動く。語と文書の
// 端の移動はキャレットのまま（Ctrl+← → の起点は語の境 #1394 の後で決める）。Vim のモード・Shift
// つき・選択が無いときはキャレット。
// 選択の端からの規則（#1393）が効くか: 通常モード・Shift なし・選択あり。判定はここ 1 か所。
[[nodiscard]] bool moves_from_selection(const EditorState &state, const MoveCaret &intent)
{
    const core::Selection selection = state.selection();
    return state.mode() == core::EditMode::ordinary &&
           intent.anchoring == core::SelectionAnchoring::collapse &&
           selection.anchor != selection.caret;
}

[[nodiscard]] core::Offset motion_origin(const EditorState &state, const MoveCaret &intent)
{
    const core::Selection selection = state.selection();
    if (!moves_from_selection(state, intent))
    {
        return selection.caret;
    }
    const auto range = core::selection_range(selection);
    switch (intent.motion)
    {
    case core::CaretMotion::previous_character:
    case core::CaretMotion::previous_line:
    case core::CaretMotion::line_start:
    case core::CaretMotion::page_up:
        return range.begin;
    case core::CaretMotion::next_character:
    case core::CaretMotion::next_line:
    case core::CaretMotion::line_end:
    case core::CaretMotion::page_down:
        return range.end;
    case core::CaretMotion::previous_word:
    case core::CaretMotion::next_word:
    case core::CaretMotion::document_start:
    case core::CaretMotion::document_end:
        return selection.caret;
    }
    std::unreachable();
}

// 選択があるときの ← → は起点（選択の端）へ畳むだけで、そこから動かない（#1393）。
[[nodiscard]] bool collapses_in_place(const EditorState &state, const MoveCaret &intent)
{
    return moves_from_selection(state, intent) &&
           (intent.motion == core::CaretMotion::previous_character ||
            intent.motion == core::CaretMotion::next_character);
}

[[nodiscard]] core::Offset anchor_for(core::SelectionAnchoring anchoring, core::Offset anchor,
                                      core::Offset caret) noexcept
{
    switch (anchoring)
    {
    case core::SelectionAnchoring::collapse:
        return caret;
    case core::SelectionAnchoring::extend:
        return anchor;
    }
    std::unreachable();
}

[[nodiscard]] core::CaretUnit caret_unit(core::EditMode mode) noexcept
{
    switch (mode)
    {
    case core::EditMode::ordinary:
        return core::CaretUnit::ordinary;
    case core::EditMode::vim:
        return core::CaretUnit::code_point;
    }
    std::unreachable();
}

[[nodiscard]] core::OffsetRange ordinary_deletion_range(const core::TextBuffer &text,
                                                        core::Offset caret,
                                                        core::DeleteDirection direction)
{
    switch (direction)
    {
    case core::DeleteDirection::backward:
        return core::OffsetRange{core::ordinary_character_boundary(
                                     text, caret, core::OrdinaryCharacterAction::backspace),
                                 caret};
    case core::DeleteDirection::forward:
        return core::OffsetRange{
            caret, core::ordinary_character_boundary(text, caret,
                                                     core::OrdinaryCharacterAction::erase_forward)};
    }
    std::unreachable();
}

// 選択が空のときの Ctrl+Backspace / Ctrl+Delete。Ctrl+← → と同じ境の 1 本の着地までを消す
// （メモ帳の実測・ADR 0009 の追補 #1394）。窓は通常モードでだけ送る。
[[nodiscard]] core::OffsetRange word_deletion_range(const core::TextBuffer &text,
                                                    core::Offset caret,
                                                    core::DeleteDirection direction)
{
    switch (direction)
    {
    case core::DeleteDirection::backward:
        return core::OffsetRange{
            core::ordinary_word_boundary(text, caret, core::OrdinaryWordDirection::backward),
            caret};
    case core::DeleteDirection::forward:
        return core::OffsetRange{
            caret, core::ordinary_word_boundary(text, caret, core::OrdinaryWordDirection::forward)};
    }
    std::unreachable();
}

// 選択が空のときの Backspace / Delete。外部から来る Vim の意図は既存の単位を保つ。
[[nodiscard]] core::OffsetRange deletion_range(const core::TextBuffer &text, core::Offset caret,
                                               const DeleteText &intent, core::EditMode mode)
{
    const core::DeleteDirection direction = intent.direction;
    switch (intent.unit)
    {
    case core::DeleteUnit::word:
        return word_deletion_range(text, caret, direction);
    case core::DeleteUnit::character:
        break;
    }
    switch (mode)
    {
    case core::EditMode::ordinary:
        return ordinary_deletion_range(text, caret, direction);
    case core::EditMode::vim:
        break;
    }
    switch (direction)
    {
    case core::DeleteDirection::backward:
        return core::OffsetRange{
            core::moved_caret(text, caret,
                              core::CaretMoveRequest{core::CaretMotion::previous_character,
                                                     single_page_line,
                                                     core::CaretUnit::code_point}),
            caret};
    case core::DeleteDirection::forward:
        return core::OffsetRange{
            caret, core::moved_caret(text, caret,
                                     core::CaretMoveRequest{core::CaretMotion::next_character,
                                                            single_page_line,
                                                            core::CaretUnit::code_point})};
    }
    std::unreachable();
}
// NORMAL / VISUAL で次の鍵を待っているか（オペレータ・回数・レジスタの名指し・1 鍵の待ち）。
// VISUAL の Esc は VISUAL を出るので、VISUAL ではオペレータと 1 鍵の待ちだけを待ちと見る（回数と
// レジスタの名指しは選択を捨ててまで取り消さない）。
[[nodiscard]] bool vim_waiting(const core::VimState &vim) noexcept
{
    const bool keyed = vim.pending.has_value() || vim.input_wait.has_value();
    switch (vim.mode)
    {
    case core::VimMode::normal:
        return keyed || vim.count.has_value() || vim.selected_register.has_value();
    case core::VimMode::insert:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        return keyed;
    }
    std::unreachable();
}

// 文書 → Emmet の出力の形と、鍵（通常モードの Tab と Ctrl+E・Vim の INSERT の `Ctrl+Y ,`）で広げる
// のに `features=emmet` のほかに要るスイッチ（ADR 0201 の決定 3・D133 の 3・D177 の 3・#2321 の段
// 2b・2c・2f）。文書は言語サーバーの languageId（core::lsp_language_id の 1 本・`.jsx` `.tsx` は
// 拡張子で javascriptreact と typescriptreact）で引く。表に無い文書は展開しない。F1
// の操作は表の全部 でスイッチに依らず広げる。
using EmmetLanguage =
    std::tuple<std::string_view, core::EmmetSyntax, std::optional<core::EditorFeature>>;

constexpr std::array emmet_languages{
    EmmetLanguage{"html", core::EmmetSyntax::html, std::nullopt},
    EmmetLanguage{"php", core::EmmetSyntax::html, std::nullopt},
    EmmetLanguage{"xml", core::EmmetSyntax::xml, std::nullopt},
    EmmetLanguage{"markdown", core::EmmetSyntax::html, core::EditorFeature::emmet_markdown},
    EmmetLanguage{"vue", core::EmmetSyntax::html, core::EditorFeature::emmet_vue},
    EmmetLanguage{"svelte", core::EmmetSyntax::html, core::EditorFeature::emmet_svelte},
    EmmetLanguage{"javascriptreact", core::EmmetSyntax::jsx, core::EditorFeature::emmet_jsx},
    EmmetLanguage{"typescriptreact", core::EmmetSyntax::jsx, core::EditorFeature::emmet_jsx}};

[[nodiscard]] const EmmetLanguage *emmet_language_of(const EditorState &state) noexcept
{
    const auto &path = state.document().path;
    const std::string_view id = core::lsp_language_id(
        state.language(), path.has_value() ? path.value().text() : std::string_view{});
    const auto found = std::ranges::find_if(emmet_languages, [id](const EmmetLanguage &row)
                                            { return std::get<0>(row) == id; });
    return found == emmet_languages.end() ? nullptr : &*found;
}

[[nodiscard]] std::optional<core::EmmetSyntax> emmet_syntax_of(const EditorState &state) noexcept
{
    const EmmetLanguage *row = emmet_language_of(state);
    if (row == nullptr)
    {
        return std::nullopt;
    }
    return std::get<1>(*row);
}

[[nodiscard]] bool is_comma(const core::VimKey &key) noexcept
{
    const auto *character = std::get_if<core::VimCharacter>(&key);
    return character != nullptr && character->code == U',';
}

[[nodiscard]] bool is_control_y(const core::VimKey &key) noexcept
{
    const auto *special = std::get_if<core::VimSpecialKey>(&key);
    return special != nullptr && *special == core::VimSpecialKey::control_y;
}

// 展開を断る理由（ADR 0201 の決定 6）。Vim は INSERT だけ（NORMAL と VISUAL の鍵の意味を黙って変え
// ない・F5 と同じ）、選択があれば段 1 では断る（選択を包むのは段 2）。
[[nodiscard]] std::optional<core::UiMessage> emmet_refusal(const EditorState &state) noexcept
{
    if (state.mode() == core::EditMode::vim && state.vim().mode != core::VimMode::insert)
    {
        return core::UiMessage::notice_emmet_insert_only;
    }
    if (core::has_selection(state.selection()))
    {
        return core::UiMessage::notice_emmet_selection;
    }
    return std::nullopt;
}

// 展開した所の行の字下げ（行頭の空白と Tab・ADR 0201 の決定 4）。読むのは行頭から最大
// emmet_abbreviation_limit バイト。
[[nodiscard]] std::string emmet_base_indent(const core::TextBuffer &text, core::Offset line_start,
                                            core::Offset caret)
{
    const std::size_t end =
        std::min(caret.value, line_start.value + core::emmet_abbreviation_limit);
    std::string head = text.text_range(line_start, core::Offset{end});
    head.resize(std::min(head.find_first_not_of(" \t"), head.size()));
    return head;
}

// 省略記法を切り出す窓（窓の頭とキャレットの左の字）。窓はキャレットの左の最大
// emmet_abbreviation_limit バイト（ADR 0201 の決定 4）。
using EmmetWindow = std::pair<std::size_t, std::string>;

[[nodiscard]] EmmetWindow emmet_window(const EditorState &state)
{
    const core::TextBuffer &text = state.text();
    const core::Offset caret = state.selection().caret;
    const core::Offset line_start = text.line_start(text.line_containing(caret));
    const std::size_t from =
        caret.value - std::min(caret.value - line_start.value, core::emmet_abbreviation_limit);
    return EmmetWindow{from, text.text_range(core::Offset{from}, caret)};
}

// 置き換える区間と展開（ADR 0201 の決定 4）。claim は窓の中の置き換えの始まりと記法の始まり。字下げ
// の 1 段は Vim の字下げの値（:set shiftwidth expandtab・通常モードも同じ値・整形と同じ）。
using EmmetSpan = std::pair<core::OffsetRange, core::EmmetExpansion>;

[[nodiscard]] std::optional<EmmetSpan> emmet_span_at(const EditorState &state,
                                                     core::EmmetSyntax syntax,
                                                     const EmmetWindow &window,
                                                     core::EmmetTabClaim claim)
{
    const core::TextBuffer &text = state.text();
    const core::Offset caret = state.selection().caret;
    const core::Offset line_start = text.line_start(text.line_containing(caret));
    const std::string base = emmet_base_indent(text, line_start, caret);
    const core::VimIndent indent = state.vim_indent();
    const std::string unit = core::vim_indent_text(core::vim_shift_columns(indent), indent);
    auto expansion = core::emmet_expanded(
        core::EmmetRequest{std::string_view{window.second}.substr(claim.abbreviation), syntax, unit,
                           base, core::newline_of(state.line_ending())});
    if (!expansion.has_value())
    {
        return std::nullopt;
    }
    return EmmetSpan{core::OffsetRange{core::Offset{window.first + claim.replaced}, caret},
                     std::move(expansion).value()};
}

// 選択の区間 range を省略記法で包んだ本文（#2473・ADR 0201 の 2026-12-25 の追補）。展開は
// emmet_expanded の 1 本で、包む行を渡すだけ。基準の字下げは選択の 1 行目の行の字下げ。
[[nodiscard]] std::optional<core::EmmetExpansion>
wrapped_expansion(const EditorState &state, core::OffsetRange range, std::string_view abbreviation)
{
    const core::TextBuffer &text = state.text();
    const auto syntax = emmet_syntax_of(state);
    if (!syntax.has_value())
    {
        return std::nullopt;
    }
    const core::LineNumber line = text.line_containing(range.begin);
    const std::string base = emmet_base_indent(text, text.line_start(line), text.line_end(line));
    const std::vector<std::string> lines =
        core::emmet_wrap_lines(text.text_range(range.begin, range.end), base);
    const core::VimIndent &indent = state.vim_indent();
    const std::string unit = core::vim_indent_text(core::vim_shift_columns(indent), indent);
    auto expansion = core::emmet_expanded(core::EmmetRequest{
        abbreviation, syntax.value(), unit, base, core::newline_of(state.line_ending()), lines});
    if (!expansion.has_value())
    {
        return std::nullopt;
    }
    core::EmmetExpansion wrapped = std::move(expansion).value();
    // 空の行は空の要素の中へ（#2509）。選択は空にならないので blank を持たない。
    if (wrapped.blank.has_value())
    {
        const std::size_t inside = wrapped.blank.value();
        wrapped.jump_begin = inside;
        wrapped.jump_end = inside;
        wrapped.stops = {core::LspSnippetStop{0, inside, inside, 0}};
    }
    return wrapped;
}

// F1・Ctrl+E・`Ctrl+Y ,` の切り出し。窓の頭まで続く列（窓より長いかもしれない）は断る。
[[nodiscard]] std::optional<EmmetSpan> emmet_span(const EditorState &state,
                                                  core::EmmetSyntax syntax)
{
    const core::TextBuffer &text = state.text();
    const EmmetWindow window = emmet_window(state);
    const core::Offset line_start = text.line_start(text.line_containing(state.selection().caret));
    const auto start = core::emmet_abbreviation_start(window.second);
    if (!start.has_value() || (start.value() == 0 && window.first > line_start.value))
    {
        return std::nullopt;
    }
    return emmet_span_at(state, syntax, window, core::EmmetTabClaim{start.value(), start.value()});
}

// Tab の切り出し（#2366・ADR 0201 の 2026-12-18 の追補 3）。遡る字は窓の手前の最大
// emmet_tab_backtrack_limit バイト（行をまたぐ）、後ろの字はキャレットから行の終わりの手前まで。
// 場所は text と置いて決め、字句器の場所は取れた後に呼び出し元が見る（text のほかの場所は既定でも
// 厳しい線でも断るので、答えは場所を先に渡したときと同じ）。キャレットの左が空か空白なら遡りの字
// を写さない。
using EmmetTabTake = std::pair<EmmetWindow, core::EmmetTabClaim>;

[[nodiscard]] std::optional<EmmetTabTake> emmet_tab_take(const EditorState &state,
                                                         core::EmmetSyntax syntax, bool strict)
{
    EmmetWindow window = emmet_window(state);
    if (window.second.empty() || window.second.back() == ' ' || window.second.back() == '\t')
    {
        return std::nullopt;
    }
    const core::TextBuffer &text = state.text();
    const core::Offset caret = state.selection().caret;
    const core::LineNumber line = text.line_containing(caret);
    const std::size_t back = window.first - std::min(window.first, core::emmet_tab_backtrack_limit);
    const std::string earlier = text.text_range(core::Offset{back}, core::Offset{window.first});
    const core::Offset line_end = text.line_end(line);
    const std::string after =
        text.text_range(caret, core::Offset{std::min(line_end.value, caret.value + 1)});
    // Svelte の頭の `{` は式（`{count}`）なので、jsx と同じく頭が `{` の記法を断る（#2321 の段
    // 2f のレビュー）。
    const bool brace_expression = state.language() == core::Language::svelte;
    const auto claim = core::emmet_tab_claim(
        core::EmmetTabRequest{earlier, window.second, window.first == text.line_start(line).value,
                              after, syntax, core::MarkupPlace::text, strict, brace_expression});
    if (!claim.has_value())
    {
        return std::nullopt;
    }
    return EmmetTabTake{std::move(window), claim.value()};
}

// 編集で行がずれたマーク（ADR 0152 の決定 6）の選択肢ごとの 1 つ。行をその場で書き換えた置き換え
// （kept）は Vim が mark_adjust を呼ばないので動かさない（#1360）。
[[nodiscard]] core::VimMarks marks_by(const core::VimMarks &marks, const core::TextBuffer &before,
                                      const core::Edit &edit, core::VimLineMarks lines)
{
    switch (lines)
    {
    case core::VimLineMarks::kept:
        return marks;
    case core::VimLineMarks::shifted:
        return core::marks_adjusted(marks, before, edit);
    }
    std::unreachable();
}

// 読み直しは行の規則 shifted と同じ（ADR 0202 の 2026-12-07 の追補 2）。
[[nodiscard]] core::VimMarks marks_by(const core::VimMarks &marks, const core::TextBuffer &before,
                                      const core::Edit &edit, ReloadedBytes /*reloaded*/)
{
    return core::marks_adjusted(marks, before, edit);
}

// 編集の列（整形 #1997 のレビュー R1・矩形 #1361 も apply_pieces から）は編集ごとに直す。
[[nodiscard]] core::VimMarks marks_by(const core::VimMarks &marks, const core::TextBuffer &before,
                                      const core::Edit & /*edit*/,
                                      const FormattingPieces &formatted)
{
    return core::marks_block_adjusted(marks, before, formatted.pieces);
}

// もう 1 つの枠の位置を写す（ADR 0148 の決定 9・#2243）。texts は編集の前と後の本文。行の規則の
// 1 つの編集（打鍵・VimReplaceRange・列を残していない単位の undo と redo）は、行を 1 行ずつその場で
// 書き換えた形なら at の載る行だけを読み直し（offset_after_line_edit）、ほかは畳んだ 1 つの Edit。
// 編集の列（整形・通常モードの列の編集・Vim の矩形と Ex の行の命令）は列で写す。読み直し（外の
// 変更）は読んだバイトの通りの 1 つの編集で写す。
using EditTexts = std::pair<const core::TextBuffer *, const core::TextBuffer *>;

[[nodiscard]] core::Offset other_offset(core::VimLineMarks /*lines*/, const core::Edit &edit,
                                        const EditTexts &texts, core::Offset at)
{
    return core::offset_after_line_edit(*texts.first, *texts.second, edit, at);
}

[[nodiscard]] core::Offset other_offset(const FormattingPieces &formatted,
                                        const core::Edit & /*edit*/, const EditTexts & /*texts*/,
                                        core::Offset at)
{
    return core::offset_after_pieces(formatted.pieces, at);
}

[[nodiscard]] core::Offset other_offset(ReloadedBytes /*reloaded*/, const core::Edit &edit,
                                        const EditTexts & /*texts*/, core::Offset at)
{
    return core::offset_after_edit(at, edit);
}

// 編集の列（整形・補完の追加の編集・その undo と redo）が窓の先頭の行より上か先頭の行に行を足した・
// 減らしたとき、先頭をその行数だけ送り、見ている本文を動かさない（キャレットの行は画面の同じ高さ・
// #2269）。先頭の行頭を列で写す。編集の前の状態で
// 写した先頭の行頭（top_start_after）を、編集の後の状態に当てる（keep_top_at）。通るのは列の単位を
// 当てる replace_by_pieces と、列の単位の undo / redo だけで、1 つの編集の replace（打鍵の道）は
// 通らない（#2274）。窓が文書の頭（1 行目の最初の画面行）から見ているときは送らない（頭に足した
// import の行が見えるまま）。
[[nodiscard]] std::optional<core::Offset>
top_start_after(const EditorState &state, std::span<const core::VimBlockEdit> pieces)
{
    if (pieces.empty() ||
        (state.scroll().first_visible.value <= 1U && state.scroll().first_row == 0))
    {
        return std::nullopt;
    }
    return core::offset_after_edits(pieces, state.text().line_start(state.scroll().first_visible));
}

void keep_top_at(EditorState &state, std::optional<core::Offset> start)
{
    if (!start.has_value())
    {
        return;
    }
    ScrollState scroll = state.scroll();
    const core::TextPosition top = state.text().position_of(start.value());
    if (top.line == scroll.first_visible)
    {
        return;
    }
    if (top.column.value != 0)
    {
        scroll.first_row = 0;
    }
    scroll.first_visible = top.line;
    state = state.with_scroll(scroll);
}

// 境界が動いたか（同じ向き・同じ帯の長さで first の長さが違う）。帯の長さが違えば窓の大きさ・面の
// 幅の変更で、境界を動かしたとは数えない。寸法が届く前（値なし）も数えない。
[[nodiscard]] bool split_divider_moved(const std::optional<core::SplitExtent> &before,
                                       const std::optional<core::SplitExtent> &after) noexcept
{
    return before.has_value() && after.has_value() &&
           before.value().dimension == after.value().dimension &&
           before.value().available == after.value().available &&
           before.value().first != after.value().first;
}

// 積む単位に持たせる列の形（#2384）。列を当てる道（FormattingPieces の trace が立つ）で、eol の
// 旗の最後の改行を足し引きせず頼んだ区間と本文のまま置き換えるときだけ作る（足し引きすると列と
// 単位の区間が合わない）。前の単位へ畳まれたら EditHistory が捨てる。
// edit は置き換える編集（区間の頭・消す本文・入れる本文）。
[[nodiscard]] std::shared_ptr<const core::EditTrace> unit_trace(const EditLines &lines,
                                                                const core::OffsetRange &asked,
                                                                std::string_view typed,
                                                                const core::Edit &edit)
{
    const auto *formatted = std::get_if<FormattingPieces>(&lines);
    if (formatted == nullptr || !formatted->trace.has_value() || edit.at != asked.begin ||
        edit.removed.size() != asked.end.value - asked.begin.value || edit.inserted != typed)
    {
        return nullptr;
    }
    return std::make_shared<const core::EditTrace>(edit.at, formatted->pieces,
                                                   formatted->trace.value());
}
} // namespace

// 選択肢が増えたら marks_by の多重定義が無くてコンパイルが落ちる（CPP-002・#1997 の 2 回目の
// レビュー P3）。
core::VimMarks detail::edited_marks(const core::VimMarks &marks, const core::TextBuffer &before,
                                    const core::Edit &edit, const EditLines &lines)
{
    return std::visit([&marks, &before, &edit](const auto &chosen)
                      { return marks_by(marks, before, edit, chosen); }, lines);
}

std::pair<core::OffsetRange, std::string>
EditorController::vim_end_of_line_kept(const core::OffsetRange &range, std::string_view text) const
{
    const core::TextBuffer &body = state_.text();
    if (state_.mode() != core::EditMode::vim || !state_.vim_eol())
    {
        return {range, std::string(text)};
    }
    // 空で旗が立つ本文（全部の行を消した後）に足す: Vim の eol のバッファと同じく改行で終わる。
    if (body.size_bytes() == 0 && !text.empty())
    {
        return {range, std::string(text) + std::string(core::newline_of(state_.line_ending()))};
    }
    // engine を通らない道（Ctrl+A の後の Delete など）が除いた本文の全部を消す: 最後の改行も消す。
    const std::size_t shown = state_.vim_text().size_bytes();
    if (!in_vim_effect_ && text.empty() && shown < body.size_bytes() && range.begin.value == 0 &&
        range.end.value >= shown && range.end.value > range.begin.value)
    {
        return {core::OffsetRange{range.begin, core::Offset{body.size_bytes()}}, std::string{}};
    }
    return {range, std::string(text)};
}

void EditorController::replace(const core::OffsetRange &asked, std::string_view typed,
                               core::EditBoundary boundary, EditLines lines)
{
    // 編集を始める瞬間のキャレット。Vim の u と Ctrl-r の戻り先で、書くのはここだけ（ADR 0052 の
    // 決定 2）。
    const core::Offset restore = state_.selection().caret;
    // eol の旗が立つ文書の最後の改行（ADR 0188 の決定 3 (a)）。範囲と本文を直すのはここの 1 か所。
    // 読み直しは読んだバイトの通りに当てる（ADR 0202 の 2026-12-07 の追補 2）。
    const auto [range, text] = std::holds_alternative<ReloadedBytes>(lines)
                                   ? std::pair{asked, std::string(typed)}
                                   : vim_end_of_line_kept(asked, typed);
    std::string removed = state_.text().text_range(range.begin, range.end);
    // 空の置き換えは本文に触れない。engine の印があれば鍵の終わりに push_empty_unit が空の単位を
    // 積む（ADR 0181 の決定 3）。
    if (removed.empty() && text.empty())
    {
        return;
    }
    if (boundary != core::EditBoundary::absorb)
    {
        interrupt_vim_insert();
    }
    // engine の外の道の編集（通常モードの意図・貼り付け・IME の確定）は INSERT の `Ctrl-o` の印を
    // 捨てる（ADR 0182 の決定 8・vim_interrupted）。engine の効果を写す編集は命令そのもの。
    if (!in_vim_effect_)
    {
        interrupt_vim_pause();
    }
    // 本文を置き換える編集は Vim の印 changed と同じ（決定 2）。鍵の印はここで使い終わる。
    vim_change_.reset();
    auto next = state_.text().replaced(range.begin, range.end, text);
    const core::Edit edit{range.begin, std::move(removed), text, restore};
    // 穴埋めの場所のずれ（#2258）。今の場所の外の編集なら穴埋めは終わる。
    follow_snippet(edit, lines);
    // 足し直した最後の改行の手前に置く（打った本文の終わり）。
    const core::Offset caret{range.begin.value + typed.size()};
    const std::size_t before = state_.history().position();
    const std::size_t content = state_.history().content_position();
    auto history = state_.history().pushed(edit, boundary, state_.text(),
                                           unit_trace(lines, asked, typed, edit));
    // 行がずれたマークを直し、最後の変更の位置を置く（ADR 0152 の決定 6・7）。変更の列には、新しい
    // undo の単位を始めた編集かを添える（追補 #1037・Vim の b_new_change）。`.` `@` の再生は命令
    // ごとに積んで 1 単位に畳むので、再生の中は最初の編集だけが新しい単位（Vim も全体で 1 つ）。
    const bool started =
        history.position() != before &&
        (!replay_history_.has_value() || before == replay_history_.value().position());
    auto marks = detail::edited_marks(state_.vim_marks(), state_.text(), edit, lines);
    marks.last_change = core::vim_last_change_of(state_.text(), edit);
    marks = core::vim_change_recorded(marks, marks.last_change.value(), started);
    // 打鍵ごとに通るので状態は写さず move の 1 段ずつで渡す（#2305）。鎖にしないのは、投げたときに
    // state_ を空で残さないため（ADR 0137 の決定 5）。前提は EditorState の move が確保しないこと
    // （VimState の写しの型 3 つは空のときだけ値で持つ）。確保する写しの型を足すなら読み直す。
    state_ = std::move(state_).with_vim_marks(std::move(marks));
    auto document = after_edit_at(state_.document(), content);
    forget_syntax_before(edit);
    note_minimap_edit(next, edit);
    language_server_edit(edit);
    adjust_other_by(edit, lines, next);
    state_ = std::move(state_).with_words_edited(edit);
    state_ = std::move(state_).with_edit(std::move(next), core::collapsed_at(caret),
                                         std::move(history), std::move(document));
    follow_caret();
}

// 列の単位（整形・補完の追加の編集・rename・ドラッグ）の置き換え。replace の 1 回に、窓の先頭を
// 送る読み（#2269 の決定 12）を前後に足す（打鍵の道の replace には足さない・#2274）。replace の
// follow_caret は位置を保留に置くだけで、解決はスクロールを読む所で 1 回（ADR 0128）なので、
// 先頭を replace の後に書いても #2269 の「先頭を保つ → 追従」の順と同じ結果になる。
void EditorController::replace_by_pieces(const core::OffsetRange &range, std::string_view text,
                                         core::EditBoundary boundary,
                                         std::span<const core::VimBlockEdit> pieces)
{
    const auto top_start = top_start_after(state_, pieces);
    replace(range, text, boundary, FormattingPieces{pieces, core::PiecesTop::kept});
    keep_top_at(state_, top_start);
}

// もう 1 つの枠を写す（ADR 0148 の決定 9）。写すのはキャレットと先頭行の行頭の 2 つの位置だけで、
// 編集の列は畳んだ 1 つの Edit でなく列で写す（区間の中の位置を端へ寄せない・#1997 のレビュー R1・
// #2243）。列は今の本文（編集の前）の上の区間で、undo は逆向きの列を渡す。1 枠ともう 1 つの枠が
// 別の文書を見ているときは何も読まない。
void EditorController::adjust_other_by(const core::Edit &edit, const EditLines &lines,
                                       const core::TextBuffer &after)
{
    const auto spots = other_spots();
    if (!spots.has_value())
    {
        return;
    }
    const EditTexts texts{&state_.text(), &after};
    const auto moved = [&edit, &lines, &texts](core::Offset at)
    {
        return std::visit([&edit, &texts, at](const auto &chosen)
                          { return other_offset(chosen, edit, texts, at); }, lines);
    };
    state_ = state_.with_other_at(moved(spots.value().first), moved(spots.value().second), after);
}

std::optional<std::pair<core::Offset, core::Offset>> EditorController::other_spots() const
{
    const PaneView *other = state_.other_pane();
    if (other == nullptr || !(other->tab == state_.autosave_ids().at(state_.active_tab())))
    {
        return std::nullopt;
    }
    return std::pair{other->caret, state_.text().line_start(other->first_visible)};
}

// 列の単位の undo と redo（#2243）。もう 1 つの枠は単位の列を本文を写さずに読んで写す。マークと
// 窓の先頭は単位の top で分ける: kept（整形と通常モードの列の編集）はマークを改行のある編集だけの
// 列で直し（改行の無い編集はマークを動かさない）、先頭を送る。unmoved（Vim の矩形と Ex の行の命令）
// は先頭の行番号を動かさない。
std::optional<core::Offset> EditorController::follow_unit(const core::EditTrace &trace,
                                                          const core::Edit &applied,
                                                          core::HistoryDirection direction,
                                                          const core::TextBuffer &next)
{
    if (const auto spots = other_spots(); spots.has_value())
    {
        state_ = state_.with_other_at(unit_offset(trace, applied, direction, spots.value().first),
                                      unit_offset(trace, applied, direction, spots.value().second),
                                      next);
    }
    switch (trace.top())
    {
    case core::PiecesTop::kept:
        undone_marks(applied,
                     FormattingPieces{unit_pieces(trace, applied, direction, true), std::nullopt});
        return top_start_after(state_, unit_pieces(trace, applied, direction, false));
    case core::PiecesTop::unmoved:
        // Vim の矩形と Ex の行の命令は 10 万行の列になり得るので、改行のある編集を含む単位は畳んだ
        // 1 つの編集で直す（この単位を残す前と同じ）。改行の無い列はマークを動かさない。
        if (unit_moves_lines(trace, applied, direction))
        {
            undone_marks(applied);
        }
        else
        {
            undone_marks(applied, FormattingPieces{});
        }
        return std::nullopt;
    }
    std::unreachable();
}

// 空の単位（ADR 0181 の決定 3）。本文の置き換えの口（LSP・ミニマップ・構文の覚え・マークの行の
// 直し・ほかの枠）を通らない。`'.` と変更の列は changed のときだけ置く（決定 5）。積む位置
// （at）は効果の後のキャレットで、INSERT へ入る鍵（空の行の `C` `cc`）なら打つ本文がこの単位に
// 畳まれる。未保存の判定は content_position の 1 本（決定 4）。
void EditorController::push_empty_unit(core::Offset restore,
                                       std::optional<core::TextPosition> changed)
{
    if (!vim_change_.has_value())
    {
        return;
    }
    const core::VimChange change = vim_change_.value();
    vim_change_.reset();
    const core::Edit edit{state_.selection().caret, std::string{}, std::string{}, restore};
    const std::size_t before = state_.history().position();
    const std::size_t content = state_.history().content_position();
    auto history = state_.history().pushed(edit, vim_boundary(), change);
    switch (change)
    {
    case core::VimChange::changed:
    {
        const bool started =
            history.position() != before &&
            (!replay_history_.has_value() || before == replay_history_.value().position());
        auto marks = state_.vim_marks();
        const core::Offset marked =
            changed.has_value() ? state_.text().offset_of(changed.value()) : edit.at;
        marks.last_change = core::vim_last_change_of(
            state_.text(), core::Edit{marked, std::string{}, std::string{}, restore});
        marks = core::vim_change_recorded(marks, marks.last_change.value(), started);
        state_ = state_.with_vim_marks(std::move(marks));
        break;
    }
    case core::VimChange::saved_only:
        break;
    }
    state_ = state_.with_history(std::move(history))
                 .with_document(after_edit_at(state_.document(), content));
}

// 覚えは line の行頭の状態で、それは line より前の行だけで決まる。編集の始まり（編集の前の本文の
// 行）が line 以降なら line より前の行は動かないので保ち、前なら捨てる（ADR 0156 の追補 #827）。
// 覚えは文書の退避番号で名指しするので、同じ文書を 2 枠で見ているときは両方に同じ判断をする。
void EditorController::forget_syntax_before(const core::Edit &edit)
{
    if (!first_syntax_.has_value() && !second_syntax_.has_value())
    {
        return;
    }
    const AutosaveId tab = state_.autosave_ids().at(state_.active_tab());
    const std::size_t line = state_.text().position_of(edit.at).line.value;
    const auto forget = [tab, line](std::optional<SyntaxStateCache> &cache)
    {
        if (cache.has_value() && cache.value().tab == tab && line < cache.value().line.value)
        {
            cache.reset();
        }
    };
    forget(first_syntax_);
    forget(second_syntax_);
}

void EditorController::move_caret_to(core::Offset caret, core::SelectionAnchoring anchoring,
                                     core::CaretAffinity affinity)
{
    const core::Offset anchor = anchor_for(anchoring, state_.selection().anchor, caret);
    state_ = state_.with_selection(core::Selection{anchor, caret}).with_caret_affinity(affinity);
    follow_caret();
}

// 打った文字（WM_CHAR・Tab・通常モードの IME の確定）。打ったときの粒（ADR 0192 の追補・#1979）と
// タイプライターの音（ADR 0211）がどちらもオフなら足すのは真偽 1 つの読みだけ。オンなら本文が変わっ
// たとき（改訂番号が進んだとき）だけ、粒は打鍵の通し番号を進め、音は打鍵の合図を覚える（空の文字列
// など本文が変わらなかった打鍵は数えない）。IME の確定は音を鳴らさない（変換中の字で鳴らした後）。
void EditorController::accept(const InsertText &intent)
{
    if (!typing_watched_)
    {
        insert_text(intent.utf8);
        return;
    }
    const std::size_t before = state_.history().revision();
    insert_text(intent.utf8);
    if (state_.history().revision() == before)
    {
        return;
    }
    if (state_.settings().caret_sparks)
    {
        ++typed_serial_;
    }
    if (!typed_by_ime_)
    {
        cue_typing_sound(core::TypingSoundCue::key);
    }
}

void EditorController::insert_text(const std::string &utf8)
{
    replace(core::selection_range(state_.selection()), utf8, core::EditBoundary::coalesce);
    typed_character(utf8);
}

void EditorController::accept(const MoveCaret &intent)
{
    interrupt_vim_pause();
    interrupt_vim_insert();
    const core::Offset origin = motion_origin(state_, intent);
    if (collapses_in_place(state_, intent))
    {
        wanted_x_.reset();
        // 畳んだキャレットは選択を描いていた側の画面行に留まる（折り返しの境目・#1393）。
        move_caret_to(origin, core::SelectionAnchoring::collapse, origin_affinity(origin));
        return;
    }
    if (move_visual(intent, origin))
    {
        return;
    }
    const core::Offset caret =
        core::moved_caret(state_.text(), origin,
                          core::CaretMoveRequest{intent.motion, settled_scroll().visible_lines,
                                                 caret_unit(state_.mode())});
    move_caret_to(caret, anchoring_in(state_.mode(), intent.anchoring));
    settle_vim_caret();
}

void EditorController::accept(const PlaceCaret &intent)
{
    interrupt_vim_insert();
    move_caret_to(core::placed_caret(state_.text(), intent.position, caret_unit(state_.mode())),
                  anchoring_in(state_.mode(), intent.anchoring), intent.affinity);
    settle_vim_caret();
    // INSERT の `Ctrl-o` の後のクリックは命令 1 つと数え、押した所で始め直す（ADR 0182 の決定 8）。
    resume_vim_insert();
}

void EditorController::accept(const CancelSelection &)
{
    // Vim の NORMAL への遷移は Vim エンジンの縦切りで同じ意図に載せる（ADR 0009 の決定 3）。
    switch (state_.mode())
    {
    case core::EditMode::vim:
        return;
    case core::EditMode::ordinary:
        break;
    }
    // 通常モードの Esc は引数の情報の札も消す（#1959・ADR 0191 の決定 6）。
    drop_signature_tip();
    // 穴埋めの途中の Esc は選択を外さず穴埋めだけを終える（#2258・VS Code と同じ）。
    if (snippet_.has_value())
    {
        snippet_.reset();
        return;
    }
    move_caret_to(state_.selection().caret, core::SelectionAnchoring::collapse);
}

// Backspace と Delete（語の削除も）。音がオンで本文が変わったときだけ消しの合図を覚える（ADR
// 0211）。
void EditorController::accept(const DeleteText &intent)
{
    if (!typing_sound_.has_value())
    {
        delete_text(intent);
        return;
    }
    const std::size_t before = state_.history().revision();
    delete_text(intent);
    if (state_.history().revision() != before)
    {
        cue_typing_sound(core::TypingSoundCue::erase);
    }
}

void EditorController::delete_text(const DeleteText &intent)
{
    // 通常モードの「空白で字下げ」の Backspace は、行頭の字下げの中なら前の字下げの位置まで消す
    // （#2250・VS Code の useTabStops）。「Tab で字下げ」と当たらない所は今までの 1 文字消し。
    if (intent.unit == core::DeleteUnit::character &&
        intent.direction == core::DeleteDirection::backward)
    {
        const auto erased = indent_erase_range();
        if (erased.has_value())
        {
            replace(erased.value(), std::string_view{}, core::EditBoundary::separate);
            return;
        }
    }
    const auto selected = core::selection_range(state_.selection());
    const auto range = core::is_empty(selected)
                           ? deletion_range(state_.text(), selected.begin, intent, state_.mode())
                           : selected;
    replace(range, std::string_view{}, core::EditBoundary::separate);
}

void EditorController::accept(const NewLine &)
{
    const std::size_t before = state_.history().revision();
    replace(core::selection_range(state_.selection()), core::newline_of(state_.line_ending()),
            core::EditBoundary::separate);
    if (state_.history().revision() != before)
    {
        cue_typing_sound(core::TypingSoundCue::line_break);
    }
}

void EditorController::accept(const SelectAll &)
{
    if (ran_windows_operation(core::EditorOperation::select_all))
    {
        return;
    }
    interrupt_vim_pause();
    interrupt_vim_insert();
    state_ = state_.with_selection(
        core::Selection{core::Offset{0}, core::Offset{state_.text().size_bytes()}});
    follow_caret();
}

void EditorController::accept(const ClipboardAction &intent)
{
    switch (intent.operation)
    {
    case ClipboardOperation::copy:
        copy_selection();
        return;
    case ClipboardOperation::cut:
        if (!ran_windows_operation(core::EditorOperation::cut))
        {
            cut_selection();
        }
        return;
    case ClipboardOperation::paste:
        if (!ran_windows_operation(core::EditorOperation::paste))
        {
            paste_clipboard();
        }
        return;
    case ClipboardOperation::paste_plain:
        if (pastes_from_os())
        {
            paste_text();
        }
        return;
    case ClipboardOperation::paste_html:
        if (pastes_from_os())
        {
            paste_html_fragment();
        }
        return;
    }
    std::unreachable();
}

// 開けない・置けない・変換できないのどれも、使う人には同じ 1 行で見せる。本文は変えない
// （ADR 0134 の決定 3・ARC-010）。成功の表示は出さない。
bool EditorController::clipboard_written(std::string_view text)
{
    if (ports_.clipboard.write(text))
    {
        return true;
    }
    state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_clipboard_unwritten));
    return false;
}

void EditorController::copy_selection()
{
    const auto block = block_selection();
    if (block.has_value())
    {
        // 矩形は行を文書の改行でつないで置く（ADR 0035 の決定 8）。
        static_cast<void>(clipboard_written(
            with_document_newlines(core::vim_block_text(state_.text(), block.value()),
                                   core::newline_of(state_.line_ending()))));
        return;
    }
    const auto range = highlighted_range();
    if (core::is_empty(range))
    {
        return;
    }
    // 置けなかったことは本文を変えず、知らせだけ出す（ADR 0134 の決定 3）。
    static_cast<void>(clipboard_written(state_.text().text_range(range.begin, range.end)));
}

void EditorController::cut_selection()
{
    const auto block = block_selection();
    if (block.has_value())
    {
        // 置けたときだけ切り取る。消す形は engine の `d` と同じ 1 本（ADR 0035 の決定 8）。
        if (!clipboard_written(
                with_document_newlines(core::vim_block_text(state_.text(), block.value()),
                                       core::newline_of(state_.line_ending()))))
        {
            return;
        }
        perform(core::vim_remove_block(block.value()));
        return;
    }
    const auto range = highlighted_range();
    if (core::is_empty(range))
    {
        return;
    }
    // 置けたときだけ切り取る。行き先の無いまま本文から消す方が損害が大きい。
    if (!clipboard_written(state_.text().text_range(range.begin, range.end)))
    {
        return;
    }
    replace(range, std::string_view{}, core::EditBoundary::separate);
}

// 一覧から選ぶ貼り付けの操作が効くか（ADR 0157 の決定 2・3）。Vim の NORMAL / VISUAL では OS の
// 貼り付けをしない（Ctrl+V は矩形の鍵・ADR 0035 の決定 9）。INSERT と通常モードだけ。
bool EditorController::pastes_from_os() const noexcept
{
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return true;
    case core::EditMode::vim:
        break;
    }
    return state_.vim().mode == core::VimMode::insert;
}

// Ctrl+V（ADR 0157 の決定 1）。HTML を読むのは、HTML があれば貼り方が変わる言語の文書だけ
// （決定 9）。HTML が無ければ今までどおり文字を読む。
void EditorController::paste_clipboard()
{
    const core::Language language = state_.language();
    const auto fragment =
        paste_kind_of(language, true) == PasteKind::text ? std::nullopt : clipboard_html();
    switch (paste_kind_of(language, fragment.has_value()))
    {
    case PasteKind::text:
        paste_text();
        return;
    case PasteKind::markdown_from_html:
        paste_markdown(fragment.value_or(std::string{}));
        return;
    case PasteKind::html_as_is:
        paste_fragment(fragment.value_or(std::string{}));
        return;
    }
    std::unreachable();
}

// 「HTML のまま貼り付け」（決定 3）。HTML が無ければ文字だけ貼って 1 行知らせる（鳴らさない）。
void EditorController::paste_html_fragment()
{
    const auto fragment = clipboard_html();
    if (fragment.has_value())
    {
        paste_fragment(fragment.value());
        return;
    }
    paste_text();
    state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_paste_no_html));
}

// 変換できなければ文字だけ貼って 1 行知らせる（決定 7・鳴らさない）。
void EditorController::paste_markdown(std::string_view fragment)
{
    const auto markdown = core::markdown_from_html(fragment);
    if (!markdown.has_value())
    {
        paste_text();
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_paste_html_unconverted));
        return;
    }
    // 変換の結果が空（script だけ・src の無い img だけなど）なら、黙って文字の貼り付けに戻す。
    // 空を貼って選択を消さない（レビュー R3）。
    if (markdown.value().empty())
    {
        paste_text();
        return;
    }
    insert_pasted(markdown.value());
}

// fragment のまま貼る。空の fragment は黙って文字の貼り付けに戻す（空を貼って選択を消さない）。
void EditorController::paste_fragment(std::string_view fragment)
{
    if (fragment.empty())
    {
        paste_text();
        return;
    }
    insert_pasted(fragment);
}

// 読めない HTML は「HTML が無い」と同じに扱う。開けない失敗は文字の読みでも同じく黙る（ADR 0134）。
std::optional<std::string> EditorController::clipboard_html()
{
    auto fragment = ports_.clipboard.html();
    if (!fragment.has_value())
    {
        return std::nullopt;
    }
    return std::move(fragment.value());
}

void EditorController::paste_text()
{
    const auto pasted = ports_.clipboard.read();
    if (!pasted)
    {
        return;
    }
    insert_pasted(pasted.value());
}

// 貼る道は 1 本（決定 8）。改行は `"+p` と同じ 2 段で文書の形に揃える（ADR 0055 の決定 2）。単独の
// `\r` は文字のまま。undo は 1 単位。
void EditorController::insert_pasted(std::string_view pasted)
{
    replace(core::selection_range(state_.selection()),
            with_document_newlines(core::clipboard_line_feeds(pasted),
                                   core::newline_of(state_.line_ending())),
            core::EditBoundary::separate);
}

// 通常モード（Vim でないモード）の Ctrl+Z / Ctrl+Y の入口。saved_only の空の単位（本文も未保存の
// 印も変えない単位）は飛ばし、次の単位を 1 回で戻す・やり直す。範囲が空の changed の単位は未保存
// の印が変わるので飛ばさず 1 回として消費する。その向きに saved_only の空の単位しか無ければ何も
// しない（ADR 0181 の追補 9・D82）。Vim の `u` `<C-r>` は perform(VimUndo) / perform(VimRedo)
// から 1 段ずつ戻す。Vim のモードの Ctrl+Z / Ctrl+Shift+Z は `u` と `Ctrl-R` の鍵へ流す（#2188）。
void EditorController::accept(const HistoryAction &intent)
{
    if (state_.mode() == core::EditMode::vim)
    {
        history_in_vim(intent.direction);
        return;
    }
    interrupt_vim_pause();
    interrupt_vim_insert();
    const auto walked = state_.history().past_saved_only_units(intent.direction);
    if (!walked.has_value())
    {
        return;
    }
    if (walked.value().position() != state_.history().position())
    {
        state_ = state_.with_history(walked.value());
    }
    switch (intent.direction)
    {
    case core::HistoryDirection::undo:
        undo_edit();
        return;
    case core::HistoryDirection::redo:
        redo_edit();
        return;
    }
    std::unreachable();
}

void EditorController::undo_edit()
{
    // undo / redo は穴埋めを終える（#2258）。
    snippet_.reset();
    const auto edit = state_.history().undo();
    if (!edit)
    {
        return;
    }
    // 再生の中の undo は畳みの起点より下の単位を戻し得る（#1672・merge_replayed_edits）。
    replay_undone_ = replay_undone_ || replay_history_.has_value();
    // 空の単位は本文に触れず 1 段を戻す（ADR 0181 の決定 3）。キャレットは単位の位置へ。Vim の
    // u_undoredo は単位が保存した行を書き戻して changed_lines を呼ぶので `'.` は単位の行になる。
    if (edit.value().removed.empty() && edit.value().inserted.empty())
    {
        undone_marks(edit.value());
        state_ = state_.with_history(state_.history().undone())
                     .with_selection(core::collapsed_at(edit.value().at));
        follow_caret();
        return;
    }
    const core::Offset at = edit.value().at;
    const core::Offset end{at.value + edit.value().inserted.size()};
    auto next = state_.text().replaced(at, end, edit.value().removed);
    const core::Offset caret{at.value + edit.value().removed.size()};
    // undo は編集の逆向き（inserted を removed に戻す）。整形の単位は逆向きの編集の列でマークと
    // もう 1 つの枠を直す（#1997 の 2 回目のレビュー P1）。
    forget_syntax_before(edit.value());
    const core::Edit undone{at, edit.value().inserted, edit.value().removed, at};
    const auto trace = state_.history().undo_trace();
    note_minimap_edit(next, undone);
    language_server_edit(undone);
    std::optional<core::Offset> top_start;
    if (trace != nullptr)
    {
        top_start = follow_unit(*trace, undone, core::HistoryDirection::undo, next);
    }
    else
    {
        adjust_other_by(undone, core::VimLineMarks::shifted, next);
        undone_marks(undone);
    }
    state_ = state_.with_words_edited(undone).with_edit(
        std::move(next), core::collapsed_at(caret), state_.history().undone(), state_.document());
    keep_top_at(state_, top_start);
    follow_caret();
}

void EditorController::redo_edit()
{
    // undo / redo は穴埋めを終える（#2258）。
    snippet_.reset();
    const auto edit = state_.history().redo();
    if (!edit)
    {
        return;
    }
    if (edit.value().removed.empty() && edit.value().inserted.empty())
    {
        undone_marks(edit.value());
        state_ = state_.with_history(state_.history().redone())
                     .with_selection(core::collapsed_at(edit.value().at));
        follow_caret();
        return;
    }
    const core::Offset at = edit.value().at;
    const core::Offset end{at.value + edit.value().removed.size()};
    auto next = state_.text().replaced(at, end, edit.value().inserted);
    const core::Offset caret{at.value + edit.value().inserted.size()};
    forget_syntax_before(edit.value());
    note_minimap_edit(next, edit.value());
    language_server_edit(edit.value());
    const core::Edit redone{at, edit.value().removed, edit.value().inserted, at};
    // 整形の単位は同じ編集の列で直す（#1997 の 2 回目のレビュー P1）。
    const auto trace = state_.history().redo_trace();
    std::optional<core::Offset> top_start;
    if (trace != nullptr)
    {
        top_start = follow_unit(*trace, redone, core::HistoryDirection::redo, next);
    }
    else
    {
        adjust_other_by(redone, core::VimLineMarks::shifted, next);
        undone_marks(redone);
    }
    state_ = state_.with_words_edited(edit.value())
                 .with_edit(std::move(next), core::collapsed_at(caret), state_.history().redone(),
                            state_.document());
    keep_top_at(state_, top_start);
    follow_caret();
}

void EditorController::accept(const ScrollLines &intent)
{
    const auto &scroll = settled_scroll();
    const auto moved = visual_view().shifted(
        core::VisualPosition{scroll.first_visible, scroll.first_row}, intent.lines);
    if (!moved)
    {
        layout_failure_ = moved.error();
        return;
    }
    state_ = state_.with_scroll(ScrollState{moved.value().line, scroll.visible_lines,
                                            moved.value().row, scroll.horizontal});
    clamp_scroll();
}

void EditorController::accept(const VisibleLines &intent)
{
    const std::size_t lines = std::max<std::size_t>(intent.lines, 1);
    // 前の頼みは前の寸法で解決してから寸法を替える（ADR 0128 の決定 4）。行高を変えた設定の
    // 頼みだけは新しい寸法を待ち、下の clamp_scroll の読みで解決する（決定 8）。
    const std::size_t previous =
        pending_clamp_ ? state_.scroll().visible_lines : settled_scroll().visible_lines;
    view_geometry_ = intent.geometry;
    window_width_ = intent.window_width;
    window_height_ = intent.window_height;
    explorer_lines_ = intent.explorer_lines;
    // 境界が動いた（帯の長さが同じで first の長さが違う・ドラッグと鍵）ときだけ、もう 1 つの枠も
    // 操作中の枠と同じ規則（先頭の行を保って収める）で収め直す。窓の大きさの変更では main のまま
    // 触らない（ADR 0148 の 2026-11-22 の追補の決定 5・レビュー R4 の R2）。
    const bool divider_moved = split_divider_moved(split_extent_, intent.split);
    split_extent_ = intent.split;
    other_geometry_ = intent.other_geometry;
    other_lines_ = intent.other_lines;
    if (divider_moved)
    {
        clamp_other_scroll();
    }
    state_ = state_.with_vim(core::vim_after_resize(state_.vim(), previous, lines));
    auto scroll = state_.scroll();
    scroll.visible_lines = lines;
    state_ = state_.with_scroll(scroll);
    clamp_scroll();
    follow_caret();
}

void EditorController::accept(const SelectEditMode &intent)
{
    close_command_input();
    // モードが変わる途中の変換は捨てる（ADR 0014 の決定 3）。
    state_ = state_.with_composition(std::nullopt);
    // Vim に入ると NORMAL で、回数もオペレータも空。通常へ戻るときも同じ形に捨てる（決定 10）。
    // INSERT の `Ctrl-o` の印も捨てる（切り替えは割り込み・ADR 0182 の決定 8）。
    core::VimState vim =
        core::vim_interrupted(core::vim_resting_from(state_.vim(), state_.vim().unnamed_register));
    // 保留の追従は入る前の本文で解く。Vim のモードは eol の文書の最後の空の行を数えないので、
    // 入った後に解くと frame を読んだかどうかで窓が変わる（ADR 0188 の決定 4）。
    // 解くのは通常モードから入るときで、旗が立つ（行の数が変わる）文書だけ。
    const bool entered_vim =
        state_.mode() != core::EditMode::vim && intent.mode == core::EditMode::vim;
    if (entered_vim && state_.text().final_line_break_bytes() > 0 && view_geometry_.width > 0)
    {
        settle_follow();
    }
    state_ = state_.with_mode(intent.mode).with_vim(std::move(vim));
    if (entered_vim)
    {
        ask_vim_keys();
    }
    switch (intent.mode)
    {
    case core::EditMode::ordinary:
    {
        clamp_scroll();
        return;
    }
    case core::EditMode::vim:
        break;
    }
    // NORMAL のキャレットは文字の上にあるので、行末を越えていたら 1 つ左へ寄せる。寸法が届く前と
    // 表示形式の問いの間は今までどおりキャレットを追う。
    if (view_geometry_.width <= 0 || display_pending(state_.display_inquiry()))
    {
        move_caret_to(core::vim_resting_caret(state_.vim_text(), state_.selection().caret),
                      core::SelectionAnchoring::collapse);
        return;
    }
    // 届いた後は画面を動かさず、外れたキャレットを見えている端の行へ入れてから寄せる。追従は
    // 頼まない（#785・ADR 0012 の決定 10 の追補）。
    const auto entered = caret_in_view();
    if (!entered)
    {
        layout_failure_ = entered.error();
    }
    // eol の文書は最後の空の行に居られないので、除いた本文の最後の行へ上がる（ADR 0188 の決定 4・
    // Vim の check_cursor）。
    const core::Offset caret =
        entered ? state_.vim_text().offset_of(entered.value().position) : state_.selection().caret;
    const core::Offset resting = core::vim_resting_caret(state_.vim_text(), caret);
    state_ = state_.with_selection(core::Selection{resting, resting})
                 .with_caret_affinity(core::CaretAffinity::leading);
}

// ---------------------------------------------------------------- IME（ADR 0014）

bool EditorController::composition_ignored() const noexcept
{
    // 入力行（面・Ex の行・検索の行）は変換を受け、下のモード（Vim の NORMAL など）の決まりは
    // 見ない（ADR 0061 決定 3・#635 の追記）。
    if (command_line_active())
    {
        return false;
    }
    // 面に焦点がある間の変換と確定は本文へ入れない（ADR 0162 の E4 の追補・IME は閉じている）。
    if (explorer_focused())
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
    switch (state_.vim().mode)
    {
    case core::VimMode::insert:
        return false;
    case core::VimMode::normal:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        return true;
    }
    std::unreachable();
}

void EditorController::accept(const ComposeText &intent)
{
    if (composition_ignored())
    {
        drop_composition(intent.composition);
        return;
    }
    dropped_composition_ = false;
    // 組み立て中の字が変わるたびに打鍵の音（ADR 0211）。文節の移動だけと入力行の変換は鳴らさない。
    const auto &composed = state_.composition();
    if (typing_sound_.has_value() && !command_line_active() &&
        (!composed.has_value() || composed.value().utf8 != intent.composition.utf8))
    {
        cue_typing_sound(core::TypingSoundCue::key);
    }
    // 本文と履歴は動かさず、差し込んだ表示中のキャレットへ画面だけを追従する（ADR 0114）。
    state_ = state_.with_composition(intent.composition);
    if (view_geometry_.width > 0 && !state_.command_input().has_value())
    {
        follow_caret();
    }
}

// IME の確定は打った鍵の入口（`map` の表）を通らない。積んだ鍵は意図の入口で先に流れている
// （ADR 0176 の決定 4）。入力行が開いていれば捨てる（VimKeyPress と同じ）。
void EditorController::type_as_vim_keys(std::string_view utf8)
{
    core::Offset at{0};
    while (at.value < utf8.size())
    {
        if (!state_.command_input().has_value())
        {
            static_cast<void>(
                step_vim(core::VimKey{core::VimCharacter{core::code_point_at(utf8, at)}}));
        }
        at = core::next_code_point(utf8, at);
    }
}

void EditorController::accept(const CommitText &intent)
{
    const bool ignored = composition_ignored();
    // 確定したら変換は終わる。本文に入るかどうかに関わらず、変換中の文字列は先に消す。
    state_ = state_.with_composition(std::nullopt);
    if (ignored)
    {
        drop_commit(intent.utf8);
        return;
    }
    dropped_composition_ = false;
    // 入力行の確定は打った文字と同じ道で入力行に入る。本文にも engine にも行かない（ADR 0061 の
    // 決定 3・#635 の追記）。上限を越えたときの知らせも、検索の preview も同じ道が出す。
    if (command_line_active())
    {
        accept(CommandText{intent.utf8});
        return;
    }
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
    {
        // 通常モードは InsertText と同じ 1 本。確定 1 回が 1 つの undo 単位（決定 4）。打ち始めの
        // 補完の面（#2257）は IME の確定では開かない（入っている間だけ印を立てる）。
        const ScopedValue<bool> ime{typed_by_ime_, true};
        accept(InsertText{intent.utf8});
        return;
    }
    case core::EditMode::vim:
        break;
    }
    // 穴埋めのまだ触っていない場所では、IME の確定も使う人の入力なので先に既定の字を消す（#2258 の
    // レビュー m1）。再生と録画の道はここを通らない。
    if (!intent.utf8.empty())
    {
        static_cast<void>(snippet_field_cleared_before(
            core::VimKey{core::VimCharacter{core::code_point_at(intent.utf8, core::Offset{0})}}));
    }
    type_as_vim_keys(intent.utf8);
}

void EditorController::accept(const InsertDateTime &)
{
    // 変換中は IME の確定を待つ（日時を変換中の文字列の前へ割り込ませない）。
    if (state_.composition().has_value())
    {
        return;
    }
    // 入力行（面・Ex の行・検索の行）は打った文字と同じ道で入れる。下のモードの決まりは見ない。
    if (command_line_active())
    {
        accept(CommandText{core::date_time_text(ports_.wall_clock.now())});
        return;
    }
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        // 選択があれば置き換え、無ければキャレットに入れる。InsertText と同じ Edit 1 回。打った文字
        // ではないので、打ったときの粒の通し番号は進めない（#1979）。
        insert_text(core::date_time_text(ports_.wall_clock.now()));
        return;
    case core::EditMode::vim:
        break;
    }
    switch (state_.vim().mode)
    {
    case core::VimMode::insert:
        // IME の確定と同じく打鍵として engine へ流す（ADR 0014）。undo は INSERT 1 回のまま。
        type_as_vim_keys(core::date_time_text(ports_.wall_clock.now()));
        return;
    case core::VimMode::normal:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        // Vim の鍵の意味を黙って変えない（D71）。時刻は読まない。待ちの途中なら、Vim が割り当ての
        // 無い鍵を受けたときと同じく Esc の道で待ちを取り消す（#1120 の R3-1）。
        // 材料は固定の文字だけなので parse は必ず成功する（不変条件・ARC-010）。
        if (vim_waiting(state_.vim()))
        {
            static_cast<void>(step_vim(core::VimKey{core::VimSpecialKey::escape}));
        }
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_date_time_insert_only));
        return;
    }
    std::unreachable();
}

void EditorController::accept(const ExpandAbbreviation &intent)
{
    // 変換中は IME の確定を待つ。入力行が開いていれば本文に触れない（一覧から選んだ後は閉じてい
    // る）。
    if (state_.composition().has_value() || command_line_active())
    {
        return;
    }
    // Vim のキー（#2507）は `Ctrl+Y ,` と同じ 1 本で、展開できなければ何も知らせない。
    if (intent.origin == OperationOrigin::key && state_.mode() == core::EditMode::vim)
    {
        static_cast<void>(vim_emmet_expanded());
        return;
    }
    const auto refusal = emmet_refusal(state_);
    if (refusal.has_value())
    {
        // NORMAL の待ちの途中なら、F5 と同じく Esc の道で待ちを取り消す（#1120 の R3-1）。
        if (state_.mode() == core::EditMode::vim && vim_waiting(state_.vim()))
        {
            static_cast<void>(step_vim(core::VimKey{core::VimSpecialKey::escape}));
        }
        state_ = state_.with_command_message(ui_notice(refusal.value()));
        return;
    }
    const auto syntax = emmet_syntax_of(state_);
    if (!syntax.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_emmet_language));
        return;
    }
    expand_abbreviation(syntax.value());
}

// 1 回の編集で置き換え（undo 1 回で戻る・戻り先は replace が書く）、最初の跳び先へ移る。仮の値が
// あれば通常モードでは選んで打てば置き換わる形にし、Vim の INSERT では仮の値の頭に置く（ADR 0201 の
// 決定 5）。跳び先が 2 つ以上なら穴埋めを始め、Tab / Shift+Tab で巡る（2026-12-17 の追補・段 2a）。
void EditorController::expand_abbreviation(core::EmmetSyntax syntax)
{
    if (!expanded_abbreviation(syntax))
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_emmet_unreadable));
    }
}

bool EditorController::expanded_abbreviation(core::EmmetSyntax syntax)
{
    const auto span = emmet_span(state_, syntax);
    if (!span.has_value())
    {
        return false;
    }
    expand_emmet(span.value().first, span.value().second);
    return true;
}

void EditorController::expand_emmet(core::OffsetRange range, const core::EmmetExpansion &expansion)
{
    replace(range, expansion.text, core::EditBoundary::separate);
    enter_snippet(range.begin, expansion.stops);
    const core::Offset begin{range.begin.value + expansion.jump_begin};
    const core::Offset end{range.begin.value + expansion.jump_end};
    if (state_.mode() == core::EditMode::ordinary && begin != end)
    {
        state_ = state_.with_selection(core::Selection{begin, end});
        follow_caret();
        return;
    }
    move_caret_to(begin, core::SelectionAnchoring::collapse);
}

std::optional<core::OffsetRange> EditorController::wrapped_range() const
{
    return wraps_line()
               ? std::optional{core::emmet_wrap_line(state_.text(), state_.selection().caret)}
               : core::emmet_wrap_range(state_.text(), highlighted_range());
}

bool EditorController::wraps_line() const noexcept
{
    return state_.mode() == core::EditMode::vim ? !core::is_visual_mode(state_.vim().mode)
                                                : !core::has_selection(state_.selection());
}

std::optional<core::UiMessage> EditorController::wrap_refusal() const
{
    const bool vim = state_.mode() == core::EditMode::vim;
    if (vim && state_.vim().mode == core::VimMode::visual_block)
    {
        return core::UiMessage::notice_wrap_block;
    }
    // 包みは engine を通らず録画に載らないので、`Ctrl+Y ,` と同じく録画中は断る。
    if (vim && state_.vim().macro_recording.has_value())
    {
        return core::UiMessage::notice_emmet_recording;
    }
    const auto range = wrapped_range();
    if (!range.has_value())
    {
        return core::UiMessage::notice_wrap_selection;
    }
    if (!emmet_syntax_of(state_).has_value())
    {
        return core::UiMessage::notice_emmet_language;
    }
    // 包んだ本文は選択より短くならないので、上限を越える選択は写さずに断る。
    if (range.value().end.value - range.value().begin.value > core::emmet_output_limit)
    {
        return core::UiMessage::notice_wrap_unreadable;
    }
    return std::nullopt;
}

void EditorController::accept(const WrapAbbreviation &)
{
    // 変換中は IME の確定を待つ。入力行が開いていれば重ねない（一覧から選んだ後は閉じている）。
    if (state_.composition().has_value() || command_line_active())
    {
        return;
    }
    const auto refusal = wrap_refusal();
    // NORMAL の待ちの途中なら、包めても包めなくても、展開と同じく Esc の道で待ちを取り消す。
    if (state_.mode() == core::EditMode::vim && state_.vim().mode == core::VimMode::normal &&
        vim_waiting(state_.vim()))
    {
        static_cast<void>(step_vim(core::VimKey{core::VimSpecialKey::escape}));
    }
    state_ = refusal.has_value()
                 ? state_.with_command_message(ui_notice(refusal.value()))
                 : state_.with_command_input(core::SearchLine::opened_wrap_abbreviation());
}

// 選択は入力行を開いた後に動きうるので、断る理由と区間は今の状態から引き直す。Vim は VISUAL を
// NORMAL に戻して（溜めた鍵と回数も捨てる）、穴埋めを始めずに最初の跳び先へ移る。
// INSERT は通常モードと同じく跳び先を巡る（F1 の展開と同じ）。
void EditorController::submit_wrap_abbreviation(const core::SearchLine &line)
{
    const std::string typed(line.text());
    close_command_input();
    const std::size_t head = typed.find_first_not_of(" \t");
    if (head == std::string::npos)
    {
        return;
    }
    const auto refusal = state_.full_preview() != nullptr
                             ? std::optional{core::UiMessage::notice_preview_full_read_only}
                             : wrap_refusal();
    const auto range = wrapped_range();
    if (refusal.has_value() || !range.has_value())
    {
        state_ = state_.with_command_message(
            ui_notice(refusal.value_or(core::UiMessage::notice_wrap_selection)));
        return;
    }
    const std::string_view abbreviation =
        std::string_view{typed}.substr(head, typed.find_last_not_of(" \t") + 1 - head);
    const auto expansion = wrapped_expansion(state_, range.value(), abbreviation);
    // 包む字の無い行の `li*` は結果が空になる。行を消さずに断る（VS Code も本文を変えない）。
    if (!expansion.has_value() || (wraps_line() && expansion.value().text.empty()))
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_wrap_unreadable));
        return;
    }
    if (state_.mode() == core::EditMode::ordinary || state_.vim().mode == core::VimMode::insert)
    {
        expand_emmet(range.value(), expansion.value());
        return;
    }
    replace(range.value(), expansion.value().text, core::EditBoundary::separate);
    leave_visual_for_formatting();
    state_ = state_.with_vim(core::vim_cancelled_input(state_.vim()));
    move_caret_to(core::Offset{range.value().begin.value + expansion.value().jump_begin},
                  core::SelectionAnchoring::collapse);
}

std::optional<std::pair<core::OffsetRange, core::EmmetExpansion>>
EditorController::emmet_tab_span() const
{
    // 安い断り（スイッチ・言語・選択・巨大な行）を先に、字句器は記法が取れた後に 1 回だけ。巨大な
    // 行は場所を見分けられないので Tab では広げない（F1 と Ctrl+E は広げる・#2366 の決め 5）。
    const core::EditorSettings &settings = state_.settings();
    const auto syntax = emmet_syntax_of(state_);
    if (!syntax.has_value() || state_.mode() != core::EditMode::ordinary ||
        core::has_selection(state_.selection()) || !emmet_key_language() ||
        !core::feature_enabled(settings, core::EditorFeature::emmet_tab) ||
        giant_line_index(state_.text(), state_.text().line_containing(state_.selection().caret)) !=
            nullptr)
    {
        return std::nullopt;
    }
    const auto take = emmet_tab_take(
        state_, syntax.value(), core::feature_enabled(settings, core::EditorFeature::emmet_strict));
    if (!take.has_value() || markup_place() != core::MarkupPlace::text)
    {
        return std::nullopt;
    }
    return emmet_span_at(state_, syntax.value(), take.value().first, take.value().second);
}

// 通常モードの Tab（#2366）。広げたら穴埋めが始まり、次の Tab は跳び先へ（段 2a）。
bool EditorController::emmet_tab_took()
{
    const auto span = emmet_tab_span();
    if (!span.has_value())
    {
        return false;
    }
    expand_emmet(span.value().first, span.value().second);
    return true;
}

// 補完の面より Emmet を先にする（D177 の (2)・`features=emmetfirst`）。Tab が取れて、記号を含む
// 省略記法のときだけ。
bool EditorController::emmet_comes_first() const
{
    if (!core::feature_enabled(state_.settings(), core::EditorFeature::emmet_first) ||
        keeps_plain_indent_keys())
    {
        return false;
    }
    const auto span = emmet_tab_span();
    return span.has_value() && core::emmet_symbolic(state_.text().text_range(
                                   span.value().first.begin, span.value().first.end));
}

bool EditorController::takes_operation_key(core::EditorOperation operation) const noexcept
{
    return operation != core::EditorOperation::expand_abbreviation ||
           (emmet_key_language() &&
            (state_.mode() == core::EditMode::ordinary || vim_emmet_ready()));
}

bool EditorController::emmet_key_language() const noexcept
{
    const EmmetLanguage *row = emmet_language_of(state_);
    const core::EditorSettings &settings = state_.settings();
    return row != nullptr && core::feature_enabled(settings, core::EditorFeature::emmet) &&
           std::get<2>(*row)
               .transform([&settings](core::EditorFeature feature)
                          { return core::feature_enabled(settings, feature); })
               .value_or(true);
}

// 印を立てる Ctrl+Y（打った鍵の入口が鍵を流す前に読む）。面（自動で開いた面と engine の補完）が
// 見えている間は面の確定、`map` の左辺の待ちに入る・右辺に替わる鍵は使う人の `map` が勝つ。engine
// が次の鍵を待つ間（`Ctrl-R` の後など）の Ctrl+Y はその引数なので立てない。
bool EditorController::vim_emmet_leads(const core::VimKey &key) const
{
    const core::VimState &vim = state_.vim();
    if (!is_control_y(key) || !emmet_key_language() || vim.mode != core::VimMode::insert ||
        vim.insert_completion != nullptr || completion_active() ||
        !state_.key_map_pending().empty() || vim_waits_for_key())
    {
        return false;
    }
    const auto mode = key_map_mode(key);
    return key_map_.mappings.empty() || !mode.has_value() ||
           std::holds_alternative<core::KeyMapPass>(
               core::key_map_step(key_map_, mode.value(), {}, key));
}

// 印の後の `,`（打った鍵の入口・穴埋めと自分のスニペットの後・`map` の表の前）。展開は F1 と同じ
// 1 本で、展開の置き換えが INSERT の単位を切る（replace の interrupt_vim_insert）。矩形の INSERT・
// 変換中・面の間・`map` の左辺の待ち・engine が鍵を待つ間・再生の中は取らない。録画中は広げず 1 行
// 知らせる（録った鍵の再生と同じく `,` が入る）。取らない `,` と、展開できる省略記法がキャレットの
// 左に無い `,` は字として入る（打った字を捨てない）。
bool EditorController::vim_emmet_took(const core::VimKey &key, bool leader)
{
    return leader && is_comma(key) && vim_emmet_expanded();
}

bool EditorController::vim_emmet_ready() const noexcept
{
    const core::VimState &vim = state_.vim();
    return vim.mode == core::VimMode::insert && !vim.block_insert.has_value() &&
           !state_.composition().has_value() && vim.insert_completion == nullptr &&
           !completion_active() && state_.key_map_pending().empty() && !vim_waits_for_key() &&
           !replay_depth_.has_value();
}

bool EditorController::vim_emmet_expanded()
{
    const auto syntax = emmet_syntax_of(state_);
    if (!vim_emmet_ready() || !syntax.has_value() || !emmet_key_language())
    {
        return false;
    }
    if (state_.vim().macro_recording.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_emmet_recording));
        return false;
    }
    return expanded_abbreviation(syntax.value());
}

void EditorController::accept(const CancelComposition &)
{
    // 捨てていた変換の終わりは、本文も画面も動かさない（知らせも残す）。
    if (std::exchange(dropped_composition_, false) && !state_.composition().has_value())
    {
        return;
    }
    state_ = state_.with_composition(std::nullopt);
    if (view_geometry_.width > 0 && !state_.command_input().has_value())
    {
        follow_caret();
    }
}
} // namespace nenenib::application
