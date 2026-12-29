#include "EditorController.hpp"

#include "EditorControllerDetail.hpp"

#include "AutosaveId.hpp"
#include "CaretShape.hpp"
#include "CommandChoice.hpp"
#include "CommandInput.hpp"
#include "CommandPalette.hpp"
#include "DiagnosticLines.hpp"
#include "DisplayInquiry.hpp"
#include "DisplayText.hpp"
#include "EasyMotionLabels.hpp"
#include "EditHistory.hpp"
#include "EditorFeature.hpp"
#include "ExResult.hpp"
#include "FeatureCosts.hpp"
#include "FolderBatch.hpp"
#include "FolderProgress.hpp"
#include "FontValueCandidates.hpp"
#include "GiantLine.hpp"
#include "GridLineRows.hpp"
#include "GridLineSource.hpp"
#include "ImeMode.hpp"
#include "ImeStance.hpp"
#include "IndentGuideLines.hpp"
#include "InsertCompletion.hpp"
#include "InvisibleLines.hpp"
#include "Language.hpp"
#include "LastResortPlan.hpp"
#include "LineSpanEvaluation.hpp"
#include "LineWalk.hpp"
#include "MatchParen.hpp"
#include "ModeLabel.hpp"
#include "Offset.hpp"
#include "PaneFrame.hpp"
#include "PaneView.hpp"
#include "PreviewFrame.hpp"
#include "PreviewView.hpp"
#include "ResolvedLanguage.hpp"
#include "SearchLine.hpp"
#include "Selection.hpp"
#include "SelectionSpan.hpp"
#include "StatusItems.hpp"
#include "SyntaxLines.hpp"
#include "TabTitle.hpp"
#include "TextCaret.hpp"
#include "TextPosition.hpp"
#include "TypingSoundMaterial.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "Utf8.hpp"
#include "VimBlockRange.hpp"
#include "VimLastVisual.hpp"
#include "VimMarkEdits.hpp"
#include "VimMode.hpp"
#include "VimSearch.hpp"
#include "VimShownCommand.hpp"
#include "VimStep.hpp"
#include "VimVisualRange.hpp"
#include "VimWantedColumn.hpp"
#include "WordTable.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
using detail::composition_view_of;
using detail::is_signal;
using detail::not_user_operation;
using detail::previewed_line;
using detail::tab_views;
using detail::typed_pattern;

namespace
{
// 読めない理由（unavailable / unreadable）は区別せず既定の dark を選ぶ（ADR 0007）。
[[nodiscard]] core::Appearance appearance_or_dark(const AppearancePort &port)
{
    const auto current = port.current();
    if (!current)
    {
        return core::Appearance::dark;
    }
    return current.value();
}

// INSERT だけがバー。NORMAL と VISUAL はブロック（採用案 第 1 節・D15 / ADR 0018 の決定 1）。
[[nodiscard]] core::CaretShape caret_shape_for(core::EditMode mode, core::VimMode vim) noexcept
{
    switch (mode)
    {
    case core::EditMode::ordinary:
        return core::CaretShape::bar;
    case core::EditMode::vim:
        break;
    }
    switch (vim)
    {
    case core::VimMode::normal:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        return core::CaretShape::block;
    case core::VimMode::insert:
        return core::CaretShape::bar;
    }
    std::unreachable();
}

// 矩形は 1 つの範囲では表せないので、VISUAL の種類で先に分かれる（ADR 0035 の決定 2）。
[[nodiscard]] std::optional<core::VimBlockRange>
visual_block_of(const core::TextBuffer &text, const core::Selection &selection, core::VimMode mode,
                const std::optional<core::VimWantedColumn> &wanted)
{
    switch (mode)
    {
    case core::VimMode::normal:
    case core::VimMode::insert:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
        return std::nullopt;
    case core::VimMode::visual_block:
        break;
    }
    return core::vim_block_range_for(text, selection, wanted);
}

// 描く選択（ADR 0022 の追補 #1526 の段 #1572）。VISUAL から開いた `:` の入力行の間は、前の選択
// （`gv` が選び直す範囲・vim_last_visual_selection）を VISUAL のときと同じ 1 本（vim_visual_range
// と vim_block_range_for）で区間にする。モード・engine の状態・`'<` `'>` は変えない（見た目だけ）。
// それ以外（入力行が閉じた・NORMAL の `:`・`d:`）は今の選択のまま。束は値で受けて返す（return が
// move になるので、矩形の行の列を写さない・#1583 L1）。
[[nodiscard]] PaneSource drawn_source(PaneSource current)
{
    const EditorState &state = current.state;
    const auto &last = state.vim_marks().last_visual;
    if (!state.visual_command_line() || state.mode() != core::EditMode::vim || !last.has_value())
    {
        return current;
    }
    const core::VimLastVisual &visual = last.value();
    const auto selection = core::vim_last_visual_selection(state.text(), visual);
    if (!selection.has_value())
    {
        return current;
    }
    return PaneSource{state,
                      core::vim_visual_range(state.text(), selection.value(), visual.mode).range,
                      visual_block_of(state.text(), selection.value(), visual.mode, visual.wanted),
                      current.pattern,
                      current.tab,
                      current.geometry};
}

// 描く範囲。矩形のあいだだけ行ごとの範囲へ差し替わる（ADR 0035 の決定 8）。短い行の右側
// （本文の無い所）は塗らない＝ Vim の既定と同じ。
[[nodiscard]] core::OffsetRange block_row(const std::optional<core::VimBlockRange> &block,
                                          core::LineNumber line, const core::OffsetRange &range)
{
    if (!block.has_value())
    {
        return range;
    }
    const core::VimBlockRange &rows = block.value();
    if (line.value < rows.first.value || line.value >= rows.first.value + rows.lines.size())
    {
        return core::OffsetRange{core::Offset{0}, core::Offset{0}};
    }
    return rows.lines.at(line.value - rows.first.value).range;
}

// incsearch の preview が着いた当たりの位置。入力中でないか当たりが無ければ absent（ADR 0041 の
// 決定 4）。
[[nodiscard]] std::optional<core::Offset> previewed_offset(const EditorState &state)
{
    const auto &preview = state.search_preview();
    if (!preview.has_value())
    {
        return std::nullopt;
    }
    const auto &match = preview.value().match;
    if (!match.has_value())
    {
        return std::nullopt;
    }
    return state.text().offset_of(match.value());
}

// 帯の順のタブの表示値（ADR 0056 の決定 7）。脇の束は置いたときの値を並べるだけで、
// 題名を作り直さない。アクティブの分は document と同じ値を差し込む。
// ステータスバーの右の 4 項目（ADR 0154 の決定 6・言語は右端）。
[[nodiscard]] std::array<core::DisplayText, core::status_item_count>
status_items_of(const EditorState &state, core::TextPosition caret, core::TextEncoding encoding)
{
    // 改行の欄は保存の形（ADR 0010 の追補 #1049 の決定 1）。選んでいなければ本文の形。
    return core::status_items_for(
        core::caret_status_item(caret, state.display_language()), encoding,
        save_line_ending_of(state.document(), state.line_ending()), state.language());
}
// 描けない失敗だけを残す（frame の欄・ADR 0133 の追補 2026-10-18）。
[[nodiscard]] std::optional<TextLayoutFailure>
drawing_failure(std::optional<TextLayoutFailure> failure) noexcept
{
    if (failure.has_value() && blocks_drawing(failure.value()))
    {
        return failure;
    }
    return std::nullopt;
}

// Ctrl+Tab の歩きを続けたまま受け取れる意図（ADR 0058 の決定 4）。歩きの 1 歩と確定、それに窓の
// 寸法・外観・帯の上のマウスとホイールのように文書もアクティブのタブも動かさない意図。これ以外の
// 意図は写す前に歩きを確定する（Ctrl を押したまま帯の上でマウスが動いても、歩きは切れない）。
// 裏の仕事の合図（WorkCompleted）も使う人の操作ではないので歩きを続ける（ADR 0062 の決定 7）。
// 自動退避の合図（AutosaveTick）も同じ理由で歩きを続ける（ADR 0137 の決定 1）。起動の問いの答え
// （RestoreAutosave / DiscardAutosave）は使う人の操作なので、ここに書かず歩きを確定する（決定 6）。
// プレビューの間引きの合図（PreviewTick）も使う人の操作ではないので歩きを続ける（ADR 0155 の
// 決定 8）。見せ方の巡回（TogglePreview）とチェックボックスの切り替え（TogglePreviewTask・ADR 0155
// の追補 24）と全面プレビューのマウス（PointPreview・改訂 18）は使う人の操作なので、ここにも
// begin_intent にも書かない。
// エクスプローラーの意図（ToggleExplorer・ExplorerKey・PointExplorer・ScrollExplorer・
// ExplorerRootChosen）も使う人の操作なので、どちらにも書かない（ADR 0162 の決定 4）。root の
// ブックマークの付け外し（ToggleRootBookmark・ADR 0198 の決定 3）も同じ側。面の幅の
// ドラッグ（ResizeExplorer・ADR 0162 の追補 D78）も使う人の操作の側で、どちらにも書かない。2 枠の
// 境界のドラッグ（ResizeSplit）と鍵（ResizePane・ADR 0148 の 2026-11-22 の追補）も同じ側。
// 面の上のマウスを載せた行（HoverExplorer・#1390）は帯の hover と同じく使う人の操作ではなく、
// not_user_operation の 1 本を経て歩きを続け、報せを消さない。
// 言語サーバーの古さの合図（LanguageServerTick）も使う人の操作ではないので歩きを続ける（ADR 0160
// の決定 6）。Ctrl つきのホイールは帯の上でも字の大きさ（AdjustFontSize）になり、歩きを確定する
// （ADR 0150 の追補・#1048）。キャレットの動きの合図（CaretMotionTick・ADR 0192 の決定 3）も
// 使う人の操作ではないので、is_signal の 1 本を経て歩きを続け、begin_intent でも知らせを消さない。
// 歩きの間は Ctrl を押しているので、ScrollTabs が歩きの間に来る
// ことは無い。題名のダブルクリックの PinTab も使う人の操作なので、ここにも begin_intent にも
// 書かない（ADR 0179 の決定 4-4）。ミニマップの押しとドラッグ（PointMinimap）はホイールの
// ScrollLines と同じく使う人の操作の側で、ここにも begin_intent にも keeps_wanted_x にも書かない
// （ADR 0171 の決定 5 の追補）。設定の面の意図（OpenSettings・CloseSettings・RevertSettings・
// StepSettings・ChangeSetting・ChooseSettingsPreset・FilterSettings・JumpSettingsSection・ADR 0170
// の 2026-11-18 の追補 2 と、画面の工程の FocusSettingsRow・ScrollSettings・#1836）も使う人の操作
// なので、ここにも begin_intent にも書かない。プレビューの表の横の送り（ScrollPreviewTable・#1883）
// ももう 1 つの枠の縦の送り ScrollPane と同じく使う人の操作なので、どちらにも書かない（歩きを
// 確定し、告知を消す）。棒に載せたマウス（HoverPreviewTable）は not_user_operation の 1 本を経る。
// 窓の位置と大きさを覚えるかの反転（ToggleRestoreWindow・ADR 0199）も使う人の操作の側で、どちらにも
// 書かない。エクスプローラーの読み直しの操作（RefreshExplorer・#2226 の段 1）も使う人の操作の側で、
// 窓が前面に戻った知らせ（WindowActivated）は合図なので is_signal の 1 本を経て歩きを続け、
// begin_intent
// でも知らせを消さない。エクスプローラーのファイル操作（RunExplorerAction・#1014）も使う
// 人の操作の側で、どちらにも書かない（ごみ箱の結果を届けるのは合図の WorkCompleted）。行コメントの
// 切り替え（ToggleComment・#2150）も本文を書く使う人の操作の側で、どちらにも書かない（全面の
// プレビューの間も通さない）。選んだ文字の掴み（HoldText・DragText・DropText・CancelTextDrag・
// #2186）もマウスの使う人の操作の側で、どちらにも書かない。スニペットのフォルダを開く・読み直す
// 操作（OpenSnippetFolder・ReloadSnippets・ADR 0205）も使う人の操作の側で、どちらにも書かない
// （読んだ結果を届けるのは合図の WorkCompleted）。Zen の出入り（ToggleZen・ADR 0208）も使う人の
// 操作の側で、どちらにも書かない。カスタマイズを開く操作（OpenCustomization・#2443）も使う人の
// 操作の側で、どちらにも書かない。設定の面の札から `.nibrc` の行を開く操作（OpenNibrcLine・
// #2200 の段 4）も同じ側。`.nibrc` のタブの本文が落ち着いた合図（NibrcCheckTick・#2443）は
// is_signal の 1 本を経る。起動で `.nibrc` を 1 回読む合図（ReadNibrc・ADR 0206 の決定 3・
// #2373）は使う人の操作ではないので、is_signal の 1 本を経て歩きを続け、begin_intent でも知らせを
// 消さない（読んだ知らせはこの意図が立てる）。設定の面を描いた後の答え（SettingsScrollSettled・
// #2523）も合図で、is_signal の 1 本を経る（ホイールの ScrollSettings は使う人の操作のまま）。
[[nodiscard]] bool keeps_tab_walk(const EditorIntent &intent) noexcept
{
    return not_user_operation(intent) || std::holds_alternative<WalkRecentTab>(intent) ||
           std::holds_alternative<SettleRecentTab>(intent) ||
           std::holds_alternative<ScrollTabs>(intent);
}

// Vim の `map` の待ちで積んだ鍵を、写す前に流さずに保つ意図（ADR 0176 の決定 4）。打った鍵
// （VimKeyPress は入口の表が積み・流す）と使う人の操作ではない意図だけ。使う人の操作（IME の
// 確定・マウス・Ctrl+Tab の歩きと確定・帯のホイール・モードを変える意図…）は、受ける前に積んだ
// 鍵を順に流す。
[[nodiscard]] bool keeps_key_map_pending(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<VimKeyPress>(intent) || not_user_operation(intent);
}

// 上下に動くときに狙う横位置を保つ意図。上下の移動そのものと、合図（is_signal の 1 本・裏の
// 仕事の完了・自動退避・プレビューの間引き・言語サーバーの古さ・`map` の待ちの時切れ。使う人の
// 操作ではない・ADR 0062 の追補・#1296）。もう 1 つの枠だけを送るホイールも操作中の枠の
// キャレットに触れないので保つ（ADR 0148 の決定 11）。これ以外の意図は写す前に狙いを捨てる。
// 合図が文書かキャレットを動かしたとき（読み終えた文書の採用・待ちの鍵を流す）は、写した後に
// apply が捨てる。
// 枠の意図（SplitPane / SwitchPane / ClosePane / ScrollPane）は使う人の操作なので、
// keeps_tab_walk と begin_intent の表には載せない（歩きを終え、告知を消す）。プレビューの表の横の
// 送り（ScrollPreviewTable・#1883）も ScrollPane と同じ側で、キャレットに触れないので狙いを保つ。
// 棒に載せたマウス（HoverPreviewTable）は面の行の hover と同じく保つ。
// マウスを動かすだけの意図（帯の載せた要素 PointTitleBar・面の載せた行 HoverExplorer）と帯の幅の
// 知らせ（TitleBarWidth）も本文とキャレットに触れないので保つ（メモ帳はマウスを動かしても狙いの桁を
// 変えない・D82・レビュー V-1428 の M-1 と F-3）。本文の寸法と DPI を運ぶ VisibleLines と外観の
// 読み直し RefreshAppearance は、画素で持つ狙いの意味を変え得るので保たない（捨てる側のまま）。
// 右クリックのメニューの開く・載せる・上下・閉じるはキャレットを動かさない（#1051）。開くときに
// キャレットを置く分（通常モードの選択の外）は、左クリックと同じく place_caret_for_menu が捨てる。
// 選んで実行する ChooseContextMenu は操作なので捨てる側。
[[nodiscard]] bool keeps_wanted_x_for_menu(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<OpenContextMenu>(intent) ||
           std::holds_alternative<OpenTabMenu>(intent) ||
           std::holds_alternative<OpenExplorerMenu>(intent) ||
           std::holds_alternative<PointContextMenu>(intent) ||
           std::holds_alternative<StepContextMenu>(intent) ||
           std::holds_alternative<CloseContextMenu>(intent);
}

// 補完の面の開く・上下・ホイール・閉じるもキャレットを動かさない（ADR 0190 の決定 5）。確定の
// ChooseCompletion は編集なので捨てる側。
[[nodiscard]] bool keeps_wanted_x_for_completion(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<OpenCompletion>(intent) ||
           std::holds_alternative<StepCompletion>(intent) ||
           std::holds_alternative<CloseCompletion>(intent) ||
           std::holds_alternative<ScrollCompletion>(intent);
}

[[nodiscard]] bool keeps_wanted_x(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<MoveCaret>(intent) || is_signal(intent) ||
           std::holds_alternative<ScrollPane>(intent) ||
           std::holds_alternative<ScrollPreviewTable>(intent) ||
           std::holds_alternative<HoverPreviewTable>(intent) ||
           std::holds_alternative<PointTitleBar>(intent) ||
           std::holds_alternative<HoverExplorer>(intent) ||
           std::holds_alternative<TitleBarWidth>(intent) ||
           std::holds_alternative<WindowDeactivated>(intent) || keeps_wanted_x_for_menu(intent) ||
           keeps_wanted_x_for_completion(intent);
}

// エクスプローラーのダブルクリックの 2 打目と組む印（explorer_clicked_）を保つ意図（#1388・
// レビュー V-1391 の R-1）。面のマウスそのもの（押しと 2 打目は accept が印を決める）と、使う人の
// 操作ではない意図（裏の仕事の合図・窓の寸法など）だけ。鍵・タブの切り替え・ほかの押しなど、
// 使う人の操作が間に入ったら印を捨て、次の 2 打目は画面の行を引く。面のホイールも印を保つ（2 打目
// は経路で引くので、行が送られても取り違えない・レビュー V-1391b の R-a・#1390）。
[[nodiscard]] bool keeps_explorer_click(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<PointExplorer>(intent) ||
           std::holds_alternative<ScrollExplorer>(intent) || not_user_operation(intent);
}

// 狙いの横位置が指す所（アクティブなタブ・本文の改訂・キャレット）。合図の前後で比べる。
using CaretAnchor = std::tuple<AutosaveId, std::size_t, core::Offset>;

[[nodiscard]] CaretAnchor caret_anchor_of(const EditorState &state)
{
    return CaretAnchor{state.autosave_ids().at(state.active_tab()), state.history().revision(),
                       state.selection().caret};
}

// 格子の照合の窓の余裕（#556）。一致の長さの上限が決まらない（`*` の繰り返し）検索は、この余裕の
// 外へ延びる一致が窓の境目で切れる（ADR 0140 の限界）。数は text の表示の窓と同じだが、ここでは
// バイト（text の表示の窓はコードポイント）。
constexpr std::size_t grid_unbounded_margin = core::giant_line_half_width;
// 窓の前後に読み足すバイト数。窓の端を code point の境目へ寄せる分と、`^` `\<` `\>` が見る
// 隣の 1 code point の分（UTF-8 で 4 バイトずつ）。
constexpr std::size_t grid_context_bytes = 8;

// 見えている範囲 visible に余裕 margin を前後に足し、行の内容 [line.begin, line.end) に収めた窓。
[[nodiscard]] core::OffsetRange
grid_search_window(core::OffsetRange line, core::OffsetRange visible, std::size_t margin) noexcept
{
    const auto begin =
        visible.begin.value - std::min(visible.begin.value - line.begin.value, margin);
    const auto end = visible.end.value + std::min(line.end.value - visible.end.value, margin);
    return core::OffsetRange{core::Offset{begin}, core::Offset{end}};
}

// bytes の at を code point の始まりへ前に寄せる / 後ろへ寄せる。
[[nodiscard]] std::size_t boundary_before(std::string_view bytes, std::size_t at) noexcept
{
    while (at > 0 && !core::is_boundary(bytes, core::Offset{at}))
    {
        --at;
    }
    return at;
}

[[nodiscard]] std::size_t boundary_after(std::string_view bytes, std::size_t at) noexcept
{
    while (at < bytes.size() && !core::is_boundary(bytes, core::Offset{at}))
    {
        ++at;
    }
    return at;
}

// 窓 window（読んだ bytes の中の位置）の当たりを、窓の前後の 1 code point の文脈を付けて照合し、
// 本文の位置 read_begin から数えた本文の位置で返す。文脈は読んだ範囲の中だけで、読んだ範囲の端が
// 行の端なら `^` `$` はそこで当たる。
[[nodiscard]] std::vector<core::OffsetRange> grid_window_matches(std::string_view bytes,
                                                                 core::OffsetRange window,
                                                                 std::size_t read_begin,
                                                                 const core::VimPattern &pattern)
{
    const auto from = boundary_before(bytes, window.begin.value);
    const auto to = boundary_after(bytes, window.end.value);
    const auto first = from == 0 ? 0 : core::previous_code_point(bytes, core::Offset{from}).value;
    const auto last =
        to == bytes.size() ? to : core::next_code_point(bytes, core::Offset{to}).value;
    auto matches = core::vim_window_matches(
        bytes.substr(first, last - first),
        core::OffsetRange{core::Offset{from - first}, core::Offset{to - first}}, pattern);
    for (auto &match : matches)
    {
        match = core::OffsetRange{core::Offset{read_begin + first + match.begin.value},
                                  core::Offset{read_begin + first + match.end.value}};
    }
    return matches;
}

// text の表示の 1 行 shown の当たりを本文の位置で返す。巨大な行の窓（ADR 0139）は格子と同じく
// 窓の前後の 1 code point を本文から文脈に読み足し、grid_window_matches で照合する（#556・
// 照合の経路は 1 本）。窓の無い行は窓 = 行の全体なので、文脈を読み足さず shown をそのまま使う。
[[nodiscard]] std::vector<core::OffsetRange>
shown_matches(const core::TextBuffer &text, const LineView &shown, const core::VimPattern &pattern)
{
    const core::OffsetRange content{text.line_start(shown.number), text.line_end(shown.number)};
    const core::Offset begin{content.begin.value + shown.window.byte};
    const core::OffsetRange window{begin, core::Offset{begin.value + shown.text.size()}};
    const auto read = grid_search_window(content, window, grid_context_bytes);
    if (read == window)
    {
        return grid_window_matches(
            shown.text, core::OffsetRange{core::Offset{0}, core::Offset{shown.text.size()}},
            begin.value, pattern);
    }
    const auto bytes = text.text_range(read.begin, read.end);
    return grid_window_matches(
        bytes,
        core::OffsetRange{core::Offset{window.begin.value - read.begin.value},
                          core::Offset{window.end.value - read.begin.value}},
        read.begin.value, pattern);
}
} // namespace

EditorController::EditorController(EditorPorts ports, core::Distribution distribution,
                                   core::TypingSoundMaterial typing_sounds,
                                   const std::vector<OpenDocument> &initial)
    : ports_(ports), distribution_(distribution), typing_sound_material_(typing_sounds),
      state_(EditorState::create(appearance_or_dark(ports.appearance), core::EditMode::ordinary))
{
    const auto inventory = ports_.themes.read();
    state_ = state_.with_themes(inventory.catalog);
    // 窓の位置と大きさの記録は窓を作る前に 1 回だけ読む（ADR 0199 の決定 1・6）。読めなければ
    // 既定（覚える・記録なし）で、起動を止めない。
    static_cast<void>(reread_window_memory());
    const auto loaded = ports_.settings.read(state_.themes());
    if (!loaded)
    {
        state_ = state_.with_settings_failure(loaded.error());
    }
    else
    {
        state_ = state_.with_settings(loaded.value().value_or(state_.settings()));
    }
    // 表示言語は設定の希望値と OS の観測から起動の 1 回だけ解決する（ADR 0123 の追補 2026-11-13 の
    // 決定 2・3）。観測は port の 1 回（GetUserDefaultUILanguage）だけで、ファイルを読まない。
    state_ = state_.with_display_language(
        core::resolved_language(state_.settings().ui_language, ports_.ui_language.observe()));
    // 面が出ている設定ならルートの木を作って読み始める（ADR 0162 の決定 3・5）。
    sync_explorer();
    sync_minimap();
    refresh_key_map();
    sync_typing_sound();
    // 起動引数のファイルは順にタブで開き、最後に開けたものがアクティブになる（ADR 0056 の決定
    // 13）。失敗は 1 意図だけの値なので、後の引数が消さないよう最後の失敗を控えて載せ直す。
    std::optional<FileFailure> failure;
    for (const OpenDocument &document : initial)
    {
        static_cast<void>(apply(document));
        failure = state_.last_failure().has_value() ? state_.last_failure() : failure;
    }
    state_ = state_.with_failure(failure);
    // ファイルの引数が無いときだけ前回のタブを戻す（ADR 0059 の決定 6・D24）。
    if (initial.empty())
    {
        restore_session();
    }
    // 起動の問いは最後にアクティブになった文書だけ（ADR 0140 の決定 2）。途中で開いた文書の印は
    // 次の引数の意図が消すので、判定は起動の終わりの 1 回だけ。ほかの文書は見るときに判定する。
    starting_ = false;
    ask_display();
    // 前回のタブを戻した後のアクティブな文書で言語サーバーを合わせる（ADR 0160 の決定 6・オフなら
    // port を呼ばない）。
    reconcile_language_server();
    // 初期ファイルも通常の意図を通す。その後で起動時の診断を載せ、最初の描画まで保持する。
    // 前回のタブの知らせがあればそれを残す（ステータスバーは 1 行）。
    if (!state_.command_message().has_value())
    {
        state_ = state_.with_command_message(inventory.notice);
    }
}

void EditorController::accept(const AdjustFontSize &intent)
{
    auto settings = state_.settings();
    settings.font_size =
        core::adjusted_font_size(settings.font_size, intent.adjustment, intent.steps);
    // 設定の面が開いている間は面の切り替えと同じくその場で効かせるだけで、書くのは閉じるときの
    // 1 回（ADR 0170 の決定 6・#1836 の差し戻し）。
    if (settings_open())
    {
        preview_settings(std::move(settings));
        return;
    }
    (void)persist_settings(std::move(settings));
}

// 表の文は検証済みの UTF-8 で短いので parse は必ず成功する（不変条件・ARC-010）。
core::DisplayText EditorController::ui_notice(core::UiMessage message) const
{
    return core::DisplayText::parse(core::ui_text(message, state_.display_language())).value();
}

core::DisplayText EditorController::ui_notice(core::UiMessage message,
                                              std::initializer_list<std::string_view> values) const
{
    return core::DisplayText::parse(
               core::ui_text_filled(message, state_.display_language(), values))
        .value();
}

bool EditorController::persist_settings(core::EditorSettings settings)
{
    if (core::same_settings(settings, state_.settings()) && !state_.settings_failure().has_value())
    {
        return true;
    }
    if (!write_settings(settings))
    {
        return false;
    }
    settings_unsaved_ = false;
    adopt_settings(std::move(settings));
    return true;
}

bool EditorController::write_settings(const core::EditorSettings &settings)
{
    const auto saved = ports_.settings.write(settings);
    if (!saved)
    {
        state_ = state_.with_settings_failure(saved.error());
        return false;
    }
    state_ = state_.with_settings_failure(std::nullopt);
    // `.nibrc` に行があれば同じ値に（ADR 0206 の決定 8・#2200 の段 4）。無い窓は値を 1
    // つ見て抜ける。
    rewrite_nibrc(settings);
    return true;
}

void EditorController::adopt_settings(core::EditorSettings settings)
{
    const bool reshaped = core::affects_line_height(state_.settings(), settings);
    state_ = state_.with_settings(std::move(settings));
    // 面の表示とルートは設定の値（ADR 0162 の決定 3）。Ex・面の `:`・意図・設定の面のどれから
    // 変えても同じ 1 本。
    sync_explorer();
    sync_minimap();
    refresh_key_map();
    sync_typing_sound();
    follow_after_settings(reshaped);
}

// 設定が変わった後の画面の後始末（追従と clamp の頼み）はここの 1 か所（#1432 のレビュー L1）。
// Vim の窓の決め直し（follow_window_setting）は Ex の経路が persist_settings より先に頼むので
// （#1524）、幅のある窓（製品）では続く clamp_scroll の解決が `:set` の確定の中で新しい設定の
// 決め直しをその場で 1 回解き、印も消える。幅の無い窓（fixture の再生・試験の窓）は clamp しない
// ので、印が後の鍵の前に解く。値が変わらず設定を書かない `:set` も同じく印が後で解く。
void EditorController::follow_after_settings(bool reshaped)
{
    if (view_geometry_.width <= 0)
    {
        return;
    }
    if (reshaped)
    {
        // 古い行高のまま組まない。clamp も頼むだけにし、窓が送る新しい幾何の後に解決する
        // （ADR 0128 の決定 8）。
        pending_clamp_ = true;
        follow_caret();
        return;
    }
    clamp_scroll();
    follow_caret();
}

// Vim は `P_RWIN` / `P_RALL` の option（`scrolloff` `wrap` `relativenumber` `hlsearch`・表は
// core の window_setting_names）を置くと、値が同じでも、次の鍵の前（鍵が無ければ描く前）に今の
// キャレットで窓を決め直す（#1432・#1524・Vim 9.1 の実測・source では check_redraw →
// changed_window_setting が VALID_TOPLINE を落とす）。追従を頼み、後の鍵の頼みが保留を置き換えても
// 解決はこの位置を先に流す印を立てる。幅のある窓では follow_after_settings の clamp_scroll がこの
// 頼みをその場で解く（文字組みは `:set` の確定の 1 回で、鍵ごとの費用は増えない）。印が後の鍵まで
// 残るのは幅の無い窓と、設定を書かない `:set`（同じ値・`hlsearch`）だけ。通常モードの追従は
// 変えない（印を立てず、今までどおり幅の決まった窓の追従だけ）。
void EditorController::follow_window_setting()
{
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return;
    case core::EditMode::vim:
        break;
    }
    follow_caret();
    setting_follow_ = pending_follow_;
}

EditorDelivery EditorController::apply(const EditorIntent &intent)
{
    // いちばん外の意図の入口の印（ADR 0137 の追補 #1625）。出口で深さを戻すのは return の直前の
    // 1 か所で、例外で抜けると戻らない（最後の砦が「意図の途中」と読む）。RAII で戻さない。
    if (intent_depth_++ == 0)
    {
        intent_mark_ = intent_mark_of(state_);
    }
    layout_failure_.reset();
    nibrc_refused_.reset();
    repaint_ = true;
    forget_unkept_marks(intent);
    const auto anchor = caret_anchor_of(state_);
    settle_tab_walk_before(keeps_tab_walk(intent));
    // 窓の寸法と帯の上のマウスは文書に触れないので、Vim の告知を消さない（ADR 0056 の決定 3）。
    // Ctrl を離したときの使った順の確定も同じ（ADR 0058 の決定 3）。窓が閉じていくときの一覧の
    // 書き出しも同じ（ADR 0059 の決定 3）。裏の仕事の合図も同じ（ADR 0062 の決定 7）。
    // 自動退避の合図とプレビューの間引きの合図も使う人の操作ではないので同じ（ADR 0137 の決定 1・
    // ADR 0155 の決定 8）。言語サーバーの古さの合図も同じ（ADR 0160 の決定 6）。起動の問いの
    // 答えは使う人の操作なので、ほかの意図と同じに 1 意図の知らせを消してから写す（決定 6）。
    begin_intent(not_user_operation(intent) || std::holds_alternative<CancelComposition>(intent) ||
                 std::holds_alternative<ScrollTabs>(intent) ||
                 std::holds_alternative<SettleRecentTab>(intent) ||
                 std::holds_alternative<EndSession>(intent) || keeps_explorer_notice(intent) ||
                 keeps_ime_notice(intent));
    settle_before(intent);
    // 写し先が足りなければここでコンパイルが落ちる＝意図が増えたことに機械が気づく（CPP-002）。
    // SelectDisplay は使う人の操作の側（歩きを終え、告知を消す）なので上の 2 つの表に載せない。
    // SelectLanguage も同じ（ADR 0154 の決定 4）。SelectSyntax も同じ（ADR 0156 の追補）。
    // 面のホイール ScrollPaletteList と幅の ResizeExplorer も使う人の操作の側なので載せない。
    // 見せ方の SetPreviewPlacement と全面のマウスの PointPreview も使う人の操作の側（ADR 0155 の
    // 改訂 16・18）。全面プレビューの間の
    // 鍵の振り分けはここの 1 か所（改訂 17・route_full_preview）で、受けた意図は写さない。
    // 起動画面の鍵の振り分けも入口のここの 1 か所（ADR 0172 の決定 4）。
    if (!route_full_preview(intent) && !route_start_screen(intent))
    {
        std::visit([this](const auto &value) { this->accept(value); }, intent);
    }
    // 閉じたタブの読みの取消と、歩き・入力行・面の終わりで留めた読みの採用（ADR 0159 の追補
    // 1・2）。
    follow_reads();
    settle_transient();
    settle_easymotion(intent);
    settle_start_screen();
    // 開いている補完の面の絞り直しと、届いた答えの取り込み（ADR 0190 の決定 5）、穴埋めの終わり方
    // （#2258）。
    settle_completion_and_snippet();
    keep_vim_character(intent);
    if (is_signal(intent) && caret_anchor_of(state_) != anchor)
    {
        wanted_x_.reset();
    }
    settle_after();
    auto delivered = timed(delivery());
    // 契約の破れは配達に 1 回だけ載せ、ここで消す（ADR 0133 の追補 2026-10-18）。次の apply の
    // 消去に頼らない。layout を作れない失敗は作り直しの apply で消えるまで frame に載る。
    layout_failure_ = drawing_failure(layout_failure_);
    --intent_depth_;
    return delivered;
}

// 写した後の片付け（配達の前）。ステータスに出た知らせを `:mes` の履歴へ集めるのは、いちばん外の
// 意図の出口のここの 1 か所（#2193 の段 2）。apply の長さの上限のため分けた。
void EditorController::settle_after()
{
    fit_command_rows();
    ask_display();
    // `.nibrc` のタブの診断（#2443）。言語サーバーが文書を合わせる前に出どころを決める。
    settle_nibrc_diagnostics();
    settle_nibrc_rewrite();
    reconcile_language_server();
    refresh_preview();
    if (intent_depth_ == 1)
    {
        record_message();
    }
}

// 写す前の片付け（begin_intent の後）。設定の面は面を開いたまま受ける意図でなければ閉じて保存する
// （保存の失敗の知らせを begin_intent が消さない順）。`:s///c` の問いは答えでない意図の前に `q` と
// 同じに終える（ADR 0168 の決定 6・入口の 1 か所）。Zen の Esc の数え（ADR 0208 の決定 7）も
// ここ。apply の長さの上限のため分けた。
void EditorController::settle_before(const EditorIntent &intent)
{
    close_vim_keys_before(intent);
    close_settings_before(intent);
    settle_pending_keys(intent);
    end_question_before(intent);
    // Zen の間の Esc を数える（ADR 0208 の決定 7）。Zen でない道は真偽 1 つの読みだけ。
    if (zen_ == core::ZenMode::on)
    {
        note_zen_escape(intent);
    }
}

// 写す前に、意図をまたいで覚えた印のうち、この意図が保たないものを捨てる。上下の移動の狙いの
// 横位置（keeps_wanted_x）と、エクスプローラーのダブルクリックの 2 打目と組む節
// （keeps_explorer_click・#1388）と、開いている右クリックのメニュー（#1051）と、タブの札
// （settle_tab_tip・#1789）と、hover の札（settle_hover・ADR 0190 の決定 6）と、起動画面の遊びの
// 演出（settle_idle_play_before・ADR 0203 の決定 5）。
void EditorController::forget_unkept_marks(const EditorIntent &intent)
{
    settle_tab_tip(intent);
    completion_note_timer_.reset();
    settle_hover(intent);
    // 起動画面の遊びの演出も使う人の操作で止め、意図はそのまま流す（ADR 0203 の決定 5）。
    settle_idle_play_before(intent);
    // リンクの札も、札の意図と使う人の操作でない意図のほかで閉じる（#1869 の段 L2）。
    close_link_card_before(intent);
    if (!keeps_wanted_x(intent))
    {
        wanted_x_.reset();
    }
    if (!keeps_explorer_click(intent))
    {
        explorer_clicked_.reset();
    }
    // 面の g の 1 打目の印（#2119 の段 1）は、面の鍵と使う人の操作でない意図のほかで消す（焦点が
    // 面を離れた・面を消した・タブを切り替えた・面を押したなど。面の鍵は入口の take_explorer_g）。
    if (!std::holds_alternative<ExplorerKey>(intent) && !not_user_operation(intent))
    {
        static_cast<void>(take_explorer_g());
    }
    // Emmet の `Ctrl+Y` の印（#2321 の段 2c）も、打った Vim の鍵（入口で倒す）と使う人の操作でない
    // 意図のほかで消す（クリック・ホイール・タブの切り替えの後の `,` は字）。
    if (!std::holds_alternative<VimKeyPress>(intent) && !not_user_operation(intent))
    {
        emmet_leader_ = false;
    }
    // 右クリックのメニューも、メニューの意図と使う人の操作でない意図のほかで閉じる（#1051）。
    close_context_menu_before(intent);
    // 補完の面も、面の意図・文字の入力・手前への削除・使う人の操作でない意図のほかで閉じる
    // （ADR 0190 の決定 5）。
    close_completion_before(intent);
}

// `map` の待ちの鍵は、待ちを保つ意図のほかは受ける前に流す（ADR 0176 の決定 4）。
// 窓が閉じていく EndSession では流さずに捨てる（保存済みの文書を未保存にしない・#1096 の
// R1-2）。待ちを保つ意図（打った Vim の鍵と使う人の操作でない意図）のほかは、「前の Vim の鍵が
// 先頭を確かめ済みで終えた」も捨てる。ホイール・タブ・モードの切り替え・クリックの後の鍵は先頭を
// 確かめ直す（#1374）。流した鍵の後で捨てるので、流した鍵どうしは引き継ぐ。
void EditorController::settle_pending_keys(const EditorIntent &intent)
{
    map_timer_.reset();
    if (std::holds_alternative<EndSession>(intent))
    {
        discard_key_map_pending();
        vim_top_kept_ = false;
    }
    else if (!keeps_key_map_pending(intent))
    {
        flush_key_map_pending();
        vim_top_kept_ = false;
    }
}

// この意図だけの描き直しの要否とタイマーの頼み（`map` の待ち・タブの札の待ち）を配達に載せる。
EditorDelivery EditorController::timed(EditorDelivery delivered) const
{
    delivered.repaint = repaint_;
    delivered.map_timer = map_timer_;
    delivered.tab_tip_timer = tab_tip_timer_;
    delivered.idle_play_timer = idle_play_timer_;
    delivered.completion_note_timer = completion_note_timer_;
    delivered.nibrc_check_timer = nibrc_check_timer_;
    return delivered;
}

EditorFrame EditorController::apply_frame(const EditorIntent &intent)
{
    static_cast<void>(apply(intent));
    return frame();
}

bool EditorController::is_composing() const noexcept
{
    return state_.composition().has_value();
}

std::vector<DocumentView> EditorController::documents() const
{
    return tab_views(state_, active_document_view());
}

// 歩いている間に歩きを続けない意図や Vim の鍵が来たら、写す前に SettleRecentTab と同じ確定を
// 通す（ADR 0058 の決定 4）。controller の入口はどれもここを通るので、窓を経ない経路でも確定が
// 漏れない。1 打鍵ごとに通るので、歩いていないときは欄を 1 つ読むだけで抜ける。
void EditorController::settle_tab_walk_before(bool keeps_walk)
{
    if (state_.tab_walking() && !keeps_walk)
    {
        accept(SettleRecentTab{});
    }
}

// 意図の出口（begin_intent と対の終わり）で、プレビューのタブが保存済みでなくなっていれば固定する
// （ADR 0179 の決定 4-1）。本文の編集・文字コードと改行の形の変更・undo で保存時点から離れる、の
// 全部をここで拾い、編集の経路ごとに書かない。印が無ければ欄を 1 つ読むだけで抜ける。
void EditorController::settle_transient()
{
    // 棚に残したごみ箱の結果も同じ出口で片付ける（歩き・変換・Vim の待ちの間は留める・#1014 の
    // レビュー m-3）。タブを閉じ得るので、下の片付けより先。
    settle_trashes();
    // 同じ意図の出口で、確定の外で閉じたオペレータ待ちの入力行の待ちも捨てる（#1549）。
    settle_vim_line();
    // 全文検索の検索語の変化・面の閉じ・開いた当たりのキャレットも同じ出口で拾い、入力行の編集の
    // 経路ごとに書かない（ADR 0167 の決定 1・5）。
    settle_project_search();
    // 参照・記号の候補を見せるときに作る（`&` `%` を打った・#1958 のレビュー R1）のも同じ出口。
    settle_listed_answers();
    // 引数の情報の札が成り立たなくなったら消す（#1959・ADR 0191 の決定 6）のも同じ出口。
    settle_signature_tip();
    // プレビュー欄の窓の要求と取消も同じ出口（選択の移動・面の閉じ・ADR 0189 の決定 4）。
    settle_finder_preview();
    // タブのメニューの帯の変わりも同じ出口（合図で読めないタブが外れた など・#1790）。
    settle_context_menu();
    if (state_.transient().has_value() && !state_.transient_saved())
    {
        state_ = state_.without_transient();
    }
}

void EditorController::begin_intent(bool keeps_message)
{
    // ファイルの失敗は 1 つの意図のあいだだけ表示値に載る（ADR 0010 の決定 9）。
    // 最後のタブを閉じる印も同じく 1 意図だけ（ADR 0056 の決定 6）。
    // 一覧で頼まれた操作も同じく 1 意図だけ（ADR 0078 の決定 8）。
    // 格子表示を聞く印も同じく 1 意図だけ（ADR 0140 の決定 2）。
    // タブのメニューのまとめて閉じる頼みも同じく 1 意図だけ（ADR 0078 の追補 #1790）。
    // 保存の前の確かめの問いも同じく 1 意図だけ（ADR 0202 の決定 6）。
    // `:qa` の族の窓を閉じる頼みも同じく 1 意図だけ（#2202）。
    if (state_.last_failure().has_value() || state_.closing() ||
        state_.close_request().has_value() || state_.operation_request().has_value() ||
        state_.tab_sweep_request().has_value() || state_.display_question() ||
        state_.outside_question().has_value() || state_.window_quit().has_value())
    {
        state_ = state_.with_intent_cleared();
    }
    unreached_tabs_ = 0;
    if (state_.command_message().has_value() && !keeps_message)
    {
        state_ = state_.with_command_message(std::nullopt);
        // 同じ知らせがこの意図でまた出たら、履歴に数え直す（`:mes`・#2193 の段 2）。
        message_seen_.reset();
    }
}

// 打ち切りは 1 回の知らせではなく今の面の状態（ADR 0062 の決定 17）。状態の知らせが出る意図では
// その 1 回だけそちらが出て、次の意図で打ち切りの 1 行へ戻る。面を閉じると出ない。
std::optional<core::DisplayText> EditorController::command_message() const
{
    if (state_.command_message().has_value())
    {
        return state_.command_message();
    }
    // 読み込み中の 1 行も今の状態の知らせで、要求が消えれば出ない（ADR 0159 の決定 4）。
    auto reading = reading_message();
    if (reading.has_value())
    {
        return reading;
    }
    // 全文検索の面の進み具合は面の表示値（CommandPaletteView.project）だけで運び、ui が入力欄の右か
    // 候補の無い行に描く。面の下の行の知らせには重ねない（ADR 0167 の G3 の追補 5）。
    if (!command_palette_active() || !palette_folder_.truncated)
    {
        return std::nullopt;
    }
    return core::DisplayText::parse(
               core::ui_text_filled(core::UiMessage::notice_folder_truncated,
                                    state_.display_language(),
                                    {std::to_string(palette_folder_.received)}))
        .value();
}

// 描く選択と Ctrl+C / Ctrl+X が覆う本文。VISUAL のあいだだけ Vim の規則で決まり、
// 表示と操作が同じ 1 本の範囲を使う（ADR 0018 の決定 5）。
core::OffsetRange EditorController::highlighted_range() const
{
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return core::selection_range(state_.selection());
    case core::EditMode::vim:
        break;
    }
    // Vim の INSERT の「まだ触っていない場所」は選択の面の色で描く（VISUAL には入らない・#2258）。
    if (snippet_.has_value() && snippet_.value().untouched &&
        state_.vim().mode == core::VimMode::insert)
    {
        return snippet_.value().fields.at(snippet_.value().current).range;
    }
    return core::vim_visual_range(state_.text(), state_.selection(), state_.vim().mode).range;
}

// 矩形は 1 つの範囲では表せないので、モードで先に分かれる（ADR 0035 の決定 2）。
std::optional<core::VimBlockRange> EditorController::block_selection() const
{
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return std::nullopt;
    case core::EditMode::vim:
        break;
    }
    return visual_block_of(state_.text(), state_.selection(), state_.vim().mode,
                           state_.vim().wanted_column);
}

PaneSource EditorController::framed_source(const core::VimPattern *pattern) const
{
    return drawn_source(PaneSource{state_, highlighted_range(), block_selection(), pattern,
                                   state_.autosave_ids().at(state_.active_tab()), view_geometry_});
}

const std::optional<core::WordTable> &EditorController::word_table() const noexcept
{
    return state_.word_table();
}

core::CompletionList EditorController::insert_completion(core::CompletionDirection direction)
{
    if (!state_.word_table().has_value() &&
        state_.text().size_bytes() <= core::word_table_byte_limit)
    {
        state_ = state_.with_word_table();
    }
    return insert_completion_list(state_, direction);
}

const core::VimState &EditorController::vim_state() const noexcept
{
    return state_.vim();
}

const SplitState &EditorController::split() const noexcept
{
    return state_.split();
}

PreviewPlacement EditorController::preview_placement() const noexcept
{
    return state_.preview_placement();
}

void EditorController::accept(const RefreshAppearance &)
{
    state_ = state_.with_appearance(appearance_or_dark(ports_.appearance));
}

// 裏の仕事の合図（ADR 0062 の決定 7・15・17）。入口は歩きも知らせも残す。collect は面が開いて
// いなくても 1 回呼んでたまりを空にする。使うのは面が開いていて今の券の batch だけ。
// 届いた分は 1 回の extended で後ろへ足す（入力と選択は core が保つ）。
// 打ち切りは今の面の欄に覚えるだけで、知らせは frame を作る command_message() が出す。
// 入力・知らせ・ほかの状態には触れない。自動退避の失敗もここで引く（ADR 0137 の決定 4）。
void EditorController::accept(const WorkCompleted &)
{
    collect_autosave();
    // 開く道の読み（ADR 0159 の決定 9）。今の券の結果だけを採る。外の変更の比べの読み（ADR 0202 の
    // 決定 4）も同じ port から引き分ける。
    collect_reads();
    // 外の変更の印の答え（ADR 0202 の決定 3・4）。頼んでいなければ呼ばない。
    collect_outside_checks();
    // エクスプローラーの分は木へ写し、port が空いたら次のフォルダを頼む（ADR 0162 の決定 5）。
    const auto batches = receive_folders();
    request_explorer_folder();
    // 退避 → フォルダ → Markdown の順（ADR 0155 の決定 6）。プレビューが閉じていれば呼ばない。
    collect_preview();
    // プレビューの画像は解析の結果の後（ADR 0155 の追補 50・新しい結果が引き継いだ券で採る）。
    collect_preview_images();
    // 言語サーバーの root を探した答え（ADR 0161 の 2026-11-22 の追補・段 S3）。頼んでいなければ
    // 呼ばない。答えで起きた子の出来事を同じ合図で読むよう、言語サーバーの集めより前。
    collect_language_roots();
    // 言語サーバー（ADR 0160 の決定 1）。子が居なければ呼ばない。
    collect_language_server();
    // 起動画面の履歴とブックマーク（ADR 0172 の決定 3）。頼んでいなければ呼ばない。
    collect_start_lists();
    // 全文検索（ADR 0167 の決定 4）。面の当たりを足すので、下の面を読む前に呼ぶ。
    collect_project_search();
    // プレビュー欄の窓（ADR 0189 の決定 4）。頼んでいなければ呼ばない。
    collect_finder_preview();
    // 場所を開く頼みの失敗（#1790）とごみ箱へ送った結果（#1014）。頼んでいなければ呼ばない。
    collect_shell_requests();
    // リンクを OS に渡す頼みの失敗（#1869 の段 L2）。頼んでいなければ呼ばない。
    collect_link_opens();
    // 設定の面の言語サーバーの探し（#1945）。頼んでいなければ呼ばない。
    collect_language_server_search();
    // 自分で登録するスニペットの読みとフォルダを開く頼み（ADR 0205）。頼んでいなければ呼ばない。
    collect_user_snippets();
    // タイプライターの音の準備・休み・再開（ADR 0211）。オフなら呼ばない。
    collect_typing_sound();
    append_palette_folders(batches);
}

void EditorController::append_palette_folders(const std::vector<FolderBatch> &batches)
{
    const auto &input = state_.command_input();
    const auto *palette =
        input.has_value() ? std::get_if<core::CommandPalette>(&input.value()) : nullptr;
    if (palette == nullptr)
    {
        return;
    }
    std::vector<core::CommandChoice> more;
    for (const FolderBatch &batch : batches)
    {
        if (batch.ticket != palette_folder_.ticket)
        {
            continue;
        }
        palette_folder_.received += batch.files.size();
        append_folder_choices(batch.files, more);
        switch (batch.progress)
        {
        case FolderProgress::more:
        case FolderProgress::complete:
        case FolderProgress::failed:
            break;
        case FolderProgress::truncated:
            palette_folder_.truncated = true;
            break;
        }
    }
    if (!more.empty())
    {
        auto extended = palette->extended(std::move(more));
        state_ = state_.with_command_input(std::move(extended));
    }
}

bool EditorController::tab_walking() const noexcept
{
    return state_.tab_walking();
}

const core::TextBuffer &EditorController::text() const noexcept
{
    return state_.text();
}

const core::EditHistory &EditorController::history() const noexcept
{
    return state_.history();
}

const core::VimMarks &EditorController::vim_marks() const noexcept
{
    return state_.vim_marks();
}

core::TitleBarInput EditorController::title_bar_input(std::int32_t width, std::uint32_t dpi) const
{
    return core::TitleBarInput{
        width, dpi, state_.tab_count(), state_.active_tab(), state_.tab_scroll(), state_.hovered()};
}

std::optional<CompositionView> EditorController::composed() const
{
    if (command_line_active())
    {
        return std::nullopt;
    }
    return composition_view_of(state_.composition());
}

std::optional<char> EditorController::recording_name() const
{
    const auto &recording = state_.vim().macro_recording;
    if (state_.mode() != core::EditMode::vim || !recording.has_value())
    {
        return std::nullopt;
    }
    // core は名前を小文字で持ち、追記（`qA`）は append の印で持つ。Vim は打った名前の
    // まま `recording @A` と出すので、追記なら大文字へ戻す。
    const char name = recording.value().name;
    return recording.value().append ? static_cast<char>(name - 'a' + 'A') : name;
}

std::optional<EditorController::SearchPattern> EditorController::search_pattern() const
{
    // 入力中は入力のパターンで塗る。解析できなければ何も塗らない（ADR 0041 の決定 4）。塗りは
    // 通常モードにも効く（「検索: 」の語も同じ最後の検索・ADR 0174 の決定 5）。
    const core::SearchLine *typing = previewed_line(state_);
    if (typing != nullptr)
    {
        auto parsed = typed_pattern(*typing, state_);
        if (!parsed.has_value())
        {
            return std::nullopt;
        }
        return SearchPattern{std::move(parsed).value()};
    }
    const auto &remembered = state_.vim().last_search;
    // `:s///c` の問いの間は置換のパターン（直前の検索）で今の当たりの枠を描く（hlsearch が off
    // でも・ 全一致の面は on のときだけ・ADR 0168 の決定 6・Vim の highlight_match）。
    const bool asking = substitute_question() != nullptr;
    if ((!asking && state_.vim().highlight != core::VimSearchHighlight::on) ||
        !remembered.has_value())
    {
        return std::nullopt;
    }
    const auto &parsed = remembered.value().parsed();
    if (!parsed)
    {
        return std::nullopt;
    }
    return SearchPattern{std::cref(parsed.value())};
}

const core::VimPattern &EditorController::frame_pattern(const core::VimPattern &pattern)
{
    return pattern;
}

const core::VimPattern *EditorController::pattern_of(const std::optional<SearchPattern> &pattern)
{
    return pattern.has_value() ? std::visit([](const auto &value) { return &frame_pattern(value); },
                                            pattern.value())
                               : nullptr;
}

const core::VimPattern &
EditorController::frame_pattern(std::reference_wrapper<const core::VimPattern> pattern)
{
    return pattern.get();
}

// 見えている 1 行ぶんの表示値。選択と検索は所有済み本文の同じ LineSpanEvaluation で投影する
// （ADR 0037 / 0095）。塗る面を持たない長さ 0 の一致は span が absent を返すので落ちる。
// 描画用の行は core の display_line 1 本で作る（ADR 0040 の決定 2）。桁は本文の桁のまま渡す。
LineView EditorController::line_view(const PaneSource &source, LineView view,
                                     const core::OffsetRange &range, core::Offset caret) const
{
    // 選択と当たりは Vim のモードが見る本文の上で引く（engine と同じ本文・ADR 0188 の決定 4）。
    const core::TextBuffer &text = source.state.vim_text();
    const core::VimPattern *pattern = source.pattern;
    const auto line = view.number;
    // 巨大な行は窓の中の本文だけを持つ。選択と当たりは窓の始まりから投影し、窓が行末に届かなければ
    // 窓の終わりを行末とみなす（ADR 0139 の限界）。
    const core::Offset start{text.line_start(line).value + view.window.byte};
    const core::Offset window_end{start.value + view.text.size()};
    const core::Offset terminator =
        window_end == text.line_end(line) ? text.line_terminator_end(line) : window_end;
    LineSpanEvaluation projection(view.text, start, terminator);
    view.selection = projection.span(range);
    if (pattern == nullptr)
    {
        return view;
    }
    // 今の一致はキャレットを含む一致。incsearch の入力中は preview の当たりを含む一致（ADR 0041
    // の決定 4）。全一致の面は hlsearch が on のときだけで、off の入力中は今の当たりの枠だけ
    // （Vim と同じ）。入力中でなければ off の search_pattern は何も返さない。
    for (const auto &found : shown_matches(text, view, *pattern))
    {
        const core::SelectionSpan span = projection.span(found);
        if (span.presence != core::SelectionPresence::present)
        {
            continue;
        }
        view.matches.push_back(span);
        if (found.begin.value <= caret.value && caret.value < found.end.value)
        {
            view.current_match = span;
        }
    }
    if (state_.vim().highlight != core::VimSearchHighlight::on)
    {
        view.matches.clear();
    }
    return view;
}

// 枠の見えている行（ADR 0148 の決定 8）。操作中の枠ももう 1 つの枠もこの 1 本を通る。スクロールは
// 呼び手（frame）が解決済み。
std::expected<std::vector<LineView>, TextLayoutFailure>
EditorController::visible_lines(const PaneSource &source, std::optional<SyntaxStateCache> &cache,
                                std::size_t &lexed) const
{
    const EditorState &state = source.state;
    const ScrollState &scroll = state.scroll();
    // 行の数は Vim のモードが見る本文の数（eol の文書は最後の空の行を数えない・ADR 0188 の決定
    // 4）。
    const std::size_t total = state.vim_text().line_count();
    const std::size_t first = std::min(scroll.first_visible.value, total);
    const std::size_t last =
        std::min(first + std::max<std::size_t>(scroll.visible_lines, 1) - 1, total);
    const core::Offset caret = source.pattern != nullptr && first <= last
                                   ? previewed_offset(state).value_or(state.selection().caret)
                                   : state.selection().caret;
    std::vector<LineView> lines;
    if (first <= last)
    {
        lines.reserve(last - first + 1);
    }
    // 見えている最初の行の行頭の字句の状態と括弧の深さ（ADR 0156 の決定 8・9・14・ADR 0193 の
    // 決定 6・11）。
    const core::Language language = walked_language(state);
    auto walk =
        first <= last
            ? visible_walk_begin(
                  state,
                  SyntaxStateCache{source.tab, language, core::LineNumber{first}, core::LexState{}},
                  cache, lexed)
            : LineWalk{};
    // text の表示の frame なので、構築は 1 升を port から読まない（格子でない）。見せている字の
    // 大きさと字体は frame の 1 回だけ導いて、位置解決と行の数えの両方へ渡す（ADR 0150 の
    // 2026-12-01 の追補の決定 2）。
    const auto &previewed = previewed_settings();
    const auto &settings = previewed.has_value() ? previewed.value() : state_.settings();
    const VisualTextView visual(state, ports_.text_layouts, source.geometry, previewed);
    auto row = -static_cast<std::int64_t>(scroll.first_row);
    for (std::size_t number = first;
         number <= last && row < static_cast<std::int64_t>(scroll.visible_lines); ++number)
    {
        const core::LineNumber line{number};
        auto shown = line_view(source, visual.line(line),
                               block_row(source.block, line, source.range), caret);
        walk = walked_line(language, walk, shown, lexed);
        diagnosed_line(state, shown);
        const auto count = screen_rows_of(shown, source.geometry, settings);
        if (!count)
        {
            return std::unexpected(count.error());
        }
        shown.screen_row = row;
        shown.screen_rows = count.value();
        row += static_cast<std::int64_t>(count.value());
        lines.push_back(std::move(shown));
    }
    mark_indent_guides(state, scroll.visible_lines, lines);
    mark_invisibles(state, lines);
    return lines;
}

// 巨大な行は折り返さないので 1 画面行（ADR 0139 の決定 2）。
std::expected<std::size_t, TextLayoutFailure>
EditorController::screen_rows_of(const LineView &shown, const core::TextViewGeometry &geometry,
                                 const core::EditorSettings &settings) const
{
    if (geometry.width <= 0 || shown.window.active)
    {
        return 1;
    }
    return ports_.text_layouts.rows(TextLayoutRequest{presented_text(shown),
                                                      settings,
                                                      geometry,
                                                      core::DisplayForm::text,
                                                      {},
                                                      {},
                                                      shown.number,
                                                      shown.tab_stop});
}

GridLineMarks EditorController::grid_marks(const PaneSource &source, core::LineNumber line,
                                           const core::OffsetRange &visible,
                                           const core::OffsetRange &selection) const
{
    const core::VimPattern *pattern = source.pattern;
    GridLineMarks marks{selection, {}, std::nullopt, 0};
    if (pattern == nullptr)
    {
        return marks;
    }
    // 照合は見えている画面行の本文の範囲に一致の長さの上限ぶんの余裕を前後に足した窓だけで、行の
    // 全体を写さない（#556）。余裕の中で始まる一致は見えている範囲に届かないので、窓の端の文脈で
    // 偽って当たっても塗られない。窓の始まりの前と終わりの後ろの 1 code point を文脈に読み、
    // `^` `$` は行の端でだけ当たる。塗るのは見えている画面行の升へ写した分だけ（GridLineRows）。
    const core::TextBuffer &text = source.state.text();
    const core::OffsetRange content{text.line_start(line), text.line_end(line)};
    const auto window = grid_search_window(
        content, visible, pattern->longest_bytes().value_or(grid_unbounded_margin));
    const auto read = grid_search_window(content, window, grid_context_bytes);
    const auto bytes = text.text_range(read.begin, read.end);
    marks.searched = bytes.size();
    const core::Offset caret =
        previewed_offset(source.state).value_or(source.state.selection().caret);
    for (const auto &found :
         grid_window_matches(bytes,
                             core::OffsetRange{core::Offset{window.begin.value - read.begin.value},
                                               core::Offset{window.end.value - read.begin.value}},
                             read.begin.value, *pattern))
    {
        if (found.begin.value >= found.end.value)
        {
            continue;
        }
        marks.matches.push_back(found);
        if (found.begin.value <= caret.value && caret.value < found.end.value)
        {
            marks.current = found;
        }
    }
    if (state_.vim().highlight != core::VimSearchHighlight::on)
    {
        marks.matches.clear();
    }
    return marks;
}

std::optional<TextLayoutFailure>
EditorController::grid_visible_rows(const PaneSource &source,
                                    std::optional<SyntaxStateCache> &cache,
                                    std::vector<GridRowView> &grid, GridTally &tally) const
{
    const EditorState &state = source.state;
    const VisualTextView view(state, ports_.text_layouts, source.geometry, previewed_settings());
    auto cells = view.grid_cells();
    if (!cells)
    {
        return cells.error();
    }
    const auto caret = view.grid_point(
        cells.value(),
        core::TextCaret{state.text().position_of(state.selection().caret), state.caret_affinity()});
    const ScrollState scroll = state.scroll();
    // 画面の下に半分かかる画面行も描く（text と同じ）。
    const auto limit = scroll.visible_lines + 1;
    std::size_t screen = 0;
    auto first_row = scroll.first_row;
    const core::LineNumber first{std::max<std::size_t>(scroll.first_visible.value, 1)};
    // 字句器は text の表示と同じ遡りと覚えから（#839・ADR 0156 の決定 8・9・14）。
    auto lex =
        first.value <= state.vim_text().line_count() && state.syntax_enabled()
            ? syntax_begin(state.text(),
                           SyntaxStateCache{source.tab, state.language(), first, core::LexState{}},
                           cache, tally.lexed)
            : std::nullopt;
    for (core::LineNumber line = first;
         line.value <= state.vim_text().line_count() && screen < limit; ++line.value)
    {
        const auto count = cells.value().rows(line);
        const auto from = std::min(first_row, count - 1);
        const auto take = std::min(count - from, limit - screen);
        const core::OffsetRange visible{
            cells.value().byte_of(line, core::GridPoint{from, 0}),
            cells.value().byte_of(line, core::GridPoint{from + take, 0})};
        auto marks = grid_marks(source, line, visible, block_row(source.block, line, source.range));
        tally.searched += marks.searched;
        tally.lexed += lex.has_value() ? 1 : 0;
        lex = grid_colored_line(state, lex, line, marks.colors);
        grid_diagnosed_line(state, line, marks.diagnostics);
        GridLineRows(GridLineSource{state, cells.value(), line, from, from + take,
                                    static_cast<std::int64_t>(screen), visible, std::move(marks),
                                    caret})
            .append_to(grid);
        screen += take;
        first_row = 0;
    }
    tally.scanned = cells.value().scanned();
    return std::nullopt;
}

DocumentView EditorController::active_document_view() const
{
    const auto &document = state_.document();
    const auto save_state = save_state_of(document, state_.history().content_position());
    DocumentView view{core::tab_title_for(document.path, save_state, state_.display_language()),
                      document.path, document.encoding, save_state, state_.last_failure()};
    view.disk = document.disk;
    return view;
}

core::GuideContext EditorController::guide_context(bool shown) const noexcept
{
    if (state_.settings().guide == core::GuideVisibility::hidden ||
        state_.command_input().has_value() || state_.command_message().has_value() ||
        recording_name().has_value() || state_.composition().has_value() || shown)
    {
        return core::GuideContext::hidden;
    }
    if (detail::untouched_untitled(state_))
    {
        return core::GuideContext::untouched_untitled;
    }
    return core::GuideContext::other;
}

std::string EditorController::shown_command()
{
    if (state_.mode() != core::EditMode::vim || state_.command_input().has_value() ||
        !core::feature_enabled(state_.settings(), core::EditorFeature::show_command))
    {
        return {};
    }
    std::string keys = core::vim_shown_keys(state_.vim(), state_.key_map_pending());
    return keys.empty() ? shown_visual_size() : keys;
}

std::string EditorController::shown_visual_size()
{
    const core::VimState &vim = state_.vim();
    if (vim.mode == core::VimMode::normal || vim.mode == core::VimMode::insert)
    {
        return {};
    }
    const AutosaveId document = state_.autosave_ids().at(state_.active_tab());
    const std::size_t revision = state_.history().revision();
    if (!shown_size_.has_value() || !(shown_size_.value().document == document) ||
        shown_size_.value().revision != revision ||
        !(shown_size_.value().selection == state_.selection()) ||
        shown_size_.value().mode != vim.mode || shown_size_.value().wanted != vim.wanted_column)
    {
        ++shown_sizes_counted_;
        shown_size_ = ShownSizeMemo{
            document,           revision,
            state_.selection(), vim.mode,
            vim.wanted_column,  core::vim_visual_size(vim, state_.vim_text(), state_.selection())};
    }
    return shown_size_.value().size;
}

std::size_t EditorController::shown_sizes_counted() const noexcept
{
    return shown_sizes_counted_;
}

core::EditorSettings EditorController::shown_settings() const
{
    const auto &previewed = previewed_settings();
    return previewed.has_value() ? previewed.value() : state_.settings();
}

const std::optional<core::EditorSettings> &EditorController::previewed_settings() const noexcept
{
    return previewed_;
}

// 覚えの鍵（焦点の候補の命令・焦点が生成した字の値の候補か・保存した設定）が同じなら何もしない
// （R19 の R2・時計は読まない）。入力行が閉じていれば覚えを捨てるだけ。作り直すのはいちばん外の
// 意図の出口と frame の入口だけで、入れ子の意図の出口では作り直さない（外の意図が借りている値を
// 消さない）。意図の途中の位置解決は前の配達の字と行高の組で解く。
void EditorController::refresh_preview()
{
    if (intent_depth_ > 1)
    {
        return;
    }
    const auto &input = state_.command_input();
    auto focused =
        input.has_value() ? focused_command_of(input.value()) : std::optional<std::string>{};
    if (!focused.has_value())
    {
        preview_focus_.reset();
        preview_base_.reset();
        previewed_.reset();
        return;
    }
    const bool font = input.has_value() && focused_font_candidate(input.value());
    if (preview_focus_ == focused && preview_font_ == font && preview_base_.has_value() &&
        core::same_settings(preview_base_.value(), state_.settings()))
    {
        return;
    }
    previewed_ = computed_preview(focused.value(), font);
    preview_focus_ = std::move(focused);
    preview_font_ = font;
    preview_base_ = state_.settings();
}

// 字の大きさと字体を重ねるのは、焦点が生成した字の値の候補のときだけ（打った値の行・`:se`・`gfn`・
// 引数を並べた形では重ねない・ADR 0150 の 2026-12-01 の追補の決定 3・R19-2 の N1）。命令の形は
// 読まず、候補の出どころで決める。配色は今までどおり評価した値を重ねる（決定 4）。
std::optional<core::EditorSettings> EditorController::computed_preview(const std::string &focused,
                                                                       bool font) const
{
    // 評価は Ex の行と同じ 1 本（窓の状態を渡す evaluated_ex・#1569 の L3）。
    const auto evaluated = evaluated_ex(focused);
    if (!evaluated)
    {
        return std::nullopt;
    }
    const auto &changed = evaluated.value().settings;
    if (!changed.has_value())
    {
        return std::nullopt;
    }
    // 重ねるのは配色と字の大きさと字体の 3 欄（ADR 0150 の決定 4 と 2026-12-01 の追補の決定 1）。
    // ほかの欄は保存した値のまま。
    auto shown = state_.settings();
    shown.theme = changed.value().theme;
    if (font)
    {
        shown.font_size = changed.value().font_size;
        shown.font_family = changed.value().font_family;
    }
    return shown;
}

// IME の構え。設定の面が開いている間は探す欄のために閉じ直さない（#1836）。
ImeStance EditorController::shown_ime_stance() const
{
    // 鍵の問いの面は字を受けないので、開いている間は閉じておく（ADR 0210 の決定 6）。
    if (vim_keys_question_open())
    {
        return ImeStance::closed;
    }
    const auto decided =
        ime_stance_of(ImeMode{state_.mode(), state_.vim().mode, state_.settings().vim_keys},
                      state_.command_input(), explorer_focused());
    return settings_open() ? ime_stance_in_settings(decided) : decided;
}

EditorDelivery EditorController::delivery() const
{
    auto settings = shown_settings();
    const auto &theme = core::selected_theme(settings, state_.appearance());
    EditorDelivery delivered{theme.appearance,
                             state_.mode(),
                             state_.vim().mode,
                             shown_ime_stance(),
                             state_.command_input().transform(input_line_prompt_of),
                             composed(),
                             command_composed(),
                             active_document_view(),
                             std::move(settings),
                             state_.settings_failure(),
                             command_message(),
                             state_.closing(),
                             state_.close_request(),
                             state_.operation_request(),
                             state_.display_question(),
                             layout_failure_,
                             true,
                             std::nullopt};
    delivered.tab_sweep = state_.tab_sweep_request();
    delivered.outside_question = state_.outside_question();
    delivered.window_quit = state_.window_quit();
    delivered.nibrc_refused = nibrc_refused_;
    return delivered;
}

namespace
{
// INSERT の `Ctrl-o` の命令を待つ間か（ステータスの `(insert)`・ADR 0182 の決定 9）。
[[nodiscard]] bool insert_paused(const EditorState &state) noexcept
{
    return core::vim_insert_paused(state.vim());
}
} // namespace

// 頼まれた追従を解決してから作る（ADR 0128 の決定 3）。解決の失敗は failure に載る。
EditorFrame EditorController::frame()
{
    const ScrollState scroll = framed_scroll();
    auto delivered = delivery();
    const auto caret = state_.text().position_of(state_.selection().caret);
    const auto &theme = core::selected_theme(delivered.settings, delivered.appearance);
    auto tabs = tab_views(state_, delivered.document);
    const auto encoding = delivered.document.encoding;
    // 問いの答えを待つ間は本文の行を読まず文字組みもしない（ADR 0140 の決定 2・renderer は
    // display_pending を見て本文を描かない）。格子では画面行が grid に載る（決定 5）。
    const bool pending = display_pending(state_.display_inquiry());
    // 全面プレビューの間は本文を描かないので、行も画面行も作らない（ADR 0155 の改訂 15・20）。
    const bool full = state_.full_preview() != nullptr;
    const bool gridded = !pending && !full && state_.display() == core::DisplayForm::grid &&
                         view_geometry_.width > 0;
    const auto pattern = search_pattern();
    const PaneSource source = framed_source(pattern_of(pattern));
    std::size_t lexed = 0;
    auto lines = pending || gridded || full
                     ? std::expected<std::vector<LineView>, TextLayoutFailure>{}
                     : visible_lines(source, syntax_cache(state_.split().active_side), lexed);
    // frame の失敗は描けないものだけ（契約の破れは配達だけに載る・ADR 0133 の追補 2026-10-18）。
    const auto failure = lines ? drawing_failure(layout_failure_) : std::optional{lines.error()};
    EditorFrame result{std::move(lines).value_or(std::vector<LineView>{}),
                       CaretView{caret, caret_shape_for(delivered.mode, delivered.vim_mode),
                                 state_.caret_affinity()},
                       scroll.first_visible,
                       state_.vim_text().line_count(),
                       delivered.appearance,
                       theme.ui,
                       theme.body,
                       delivered.mode,
                       delivered.vim_mode,
                       delivered.ime,
                       {},
                       recording_name(),
                       std::move(delivered.composition),
                       std::move(delivered.command_composition),
                       std::move(delivered.document),
                       status_items_of(state_, caret, encoding),
                       std::move(delivered.settings),
                       std::move(delivered.settings_failure),
                       command_line_view(),
                       std::move(delivered.command_message),
                       command_palette_view(),
                       std::move(tabs),
                       state_.active_tab(),
                       state_.tab_scroll(),
                       state_.hovered(),
                       delivered.closing,
                       delivered.close_request,
                       delivered.operation_request,
                       delivered.display_question,
                       {},
                       failure,
                       scroll.horizontal,
                       state_.display(),
                       pending};
    result.hidden_line_break = &state_.vim_text() != &state_.text();
    finish_frame(result, source, gridded, lexed);
    return result;
}

// frame の後半。格子の画面行・字句器の数・もう 1 つの枠を載せる。
void EditorController::finish_frame(EditorFrame &result, const PaneSource &source, bool gridded,
                                    std::size_t lexed)
{
    // 表示言語の文（ADR 0123 の追補 2026-11-13）。モードの名前と案内はここで今の言語から引く。
    result.language = state_.display_language();
    result.mode_label =
        core::mode_label(result.mode, result.vim_mode, insert_paused(state_), result.language);
    result.shown_command = shown_command();
    result.guide = core::operation_guide(guide_context(!result.shown_command.empty()), result.mode,
                                         result.language, state_.settings().vim_keys);
    // タブの札（#1789）。札が無いときの分岐はこの 1 つ（shown_tab_tip の入口）。
    result.tab_tip = shown_tab_tip();
    // hover の札（ADR 0190 の決定 6）。答えが無いときの分岐はこの 1 つ（shown_hover の入口）。
    result.hover = shown_hover();
    // リンクの札（#1869 の段 L2）。見せている結果に同じリンクがある間だけ（shown_link_card
    // の入口）。
    result.link_card = shown_link_card();
    if (gridded)
    {
        GridTally tally{0, 0, lexed};
        const auto grid_failure =
            grid_visible_rows(source, syntax_cache(state_.split().active_side), result.grid, tally);
        result.layout_failure = grid_failure.has_value() ? grid_failure : result.layout_failure;
        result.grid_scanned = tally.scanned;
        result.grid_searched = tally.searched;
        lexed = tally.lexed;
    }
    // 引数の情報の札（#1959・ADR 0191 の決定 6）。格子の画面行を作った後に照合する（#1968 の
    // レビュー R-a）。札が無いときの分岐は shown_signature の入口。
    result.signature = shown_signature(result);
    result.syntax_lexed = lexed;
    // matchparen は操作中の枠の text の表示の行だけ（ADR 0164・格子と問いの間は行が空）。
    mark_bracket(state_, state_.scroll().visible_lines, result.lines);
    // イージーモーションの印も同じ行に写す（ADR 0163 の決定 6・格子では跳び先が無い）。
    mark_labels(state_, result.lines);
    mark_active_indent_guide(state_, result.lines);
    add_other_pane(result, source.pattern);
    result.explorer = explorer_view();
    add_minimap(result);
    add_diagnostics(result);
    add_language_server_status(result);
    result.start_screen = start_screen_view();
    result.context_menu = context_menu_view();
    // 補完の面で選んでいる行の説明の欄は、frame を作るときに選んだ 1 件だけ整える（#2337・答えの
    // 届いた合図の道も打鍵の道も同じ 1 か所・選んだ行が変わらなければ覚えを使う）。
    settle_completion_note();
    result.completion = completion_view();
    // ゴーストテキスト（ADR 0200 の決定 2・#2137）。出さないときの分岐は shown_ghost の入口。
    result.ghost = shown_ghost(result);
    // 落とす位置の印（#2186 の段 1）。掴んでいなければ欄を 1 つ読むだけ。
    result.text_drop = shown_text_drop();
    result.settings_panel = settings_view();
    result.vim_keys_question = vim_keys_question_;
    result.caret_motion = caret_motion_clock_;
    result.caret_sparks = caret_sparks_clock_;
    result.typed = typed_serial_;
    result.idle_play = idle_play_view();
    result.zen = zen_;
    result.zen_characters = zen_characters();
}

std::optional<SyntaxStateCache> &EditorController::syntax_cache(core::PaneSide side) noexcept
{
    switch (side)
    {
    case core::PaneSide::first:
        return first_syntax_;
    case core::PaneSide::second:
        return second_syntax_;
    }
    std::unreachable();
}

std::optional<SyntaxStateCache> &EditorController::passive_syntax_cache() noexcept
{
    switch (state_.split().active_side)
    {
    case core::PaneSide::first:
        return second_syntax_;
    case core::PaneSide::second:
        return first_syntax_;
    }
    std::unreachable();
}

// もう 1 つの枠の表示値（ADR 0148 の決定 8）。行は操作中の枠と同じ visible_lines /
// grid_visible_rows を、もう 1 つの枠を操作中の枠の形で読む写しから作る。幅は両枠で等しいので
// 同じ寸法を渡す（決定 1）。選択は無く、検索の面は両枠に塗る（限界）。
void EditorController::add_other_pane(EditorFrame &result, const core::VimPattern *pattern)
{
    result.layout = state_.split().layout;
    result.share = state_.split().share;
    result.gutters = pane_gutters();
    result.active_side = state_.split().active_side;
    // 全面の間は本文の枠ももう 1 つの枠も描かない（隠した枠は状態に保つ・ADR 0155 の改訂 15）。
    // 錨の写し方は側の枠と同じ（決定 7・11）。
    if (const PreviewView *full = state_.full_preview(); full != nullptr)
    {
        const core::Offset anchor =
            full->follows ? state_.text().line_start(result.first_visible) : full->anchor;
        result.full_preview =
            PreviewFrame{full->document,      anchor,
                         full->notice,        full->selection,
                         full->images,        state_.table_scrolls().offsets,
                         preview_table_lit(), full->nudge,
                         full->pending,       full->follows ? std::nullopt : full->anchor_block};
        return;
    }
    const auto &other = state_.split().other;
    if (!other.has_value())
    {
        return;
    }
    // Zen の間は操作中の枠だけを見せる（割りは状態に残す・ADR 0208 の決定 4）。1 枠の道は通らない。
    if (zen_ == core::ZenMode::on)
    {
        result.layout = core::SplitLayout::none;
        return;
    }
    std::visit([this, &result, pattern](const auto &view)
               { this->add_other_view(result, pattern, view); }, other.value());
}

// プレビューの枠は値の写しだけで、本文を歩かない（ADR 0155 の決定 11）。追従の間の錨は本文の
// 先頭行の行頭（決定 7）。
void EditorController::add_other_view(EditorFrame &result, const core::VimPattern *,
                                      const PreviewView &view) const
{
    const core::Offset anchor =
        view.follows ? state_.text().line_start(result.first_visible) : view.anchor;
    result.other =
        PreviewFrame{view.document,       anchor,
                     view.notice,         std::nullopt,
                     view.images,         state_.table_scrolls().offsets,
                     preview_table_lit(), view.nudge,
                     view.pending,        view.follows ? std::nullopt : view.anchor_block};
}

void EditorController::add_other_view(EditorFrame &result, const core::VimPattern *pattern,
                                      const PaneView &view)
{
    const auto pane = other_pane_viewed();
    if (!pane.has_value())
    {
        return;
    }
    const auto &ids = state_.autosave_ids();
    const auto found = std::ranges::find(ids, view.tab);
    if (found == ids.end())
    {
        return;
    }
    const auto position = static_cast<std::size_t>(std::distance(ids.begin(), found));
    const EditorState &state = pane.value();
    const PaneSource source{state,        core::selection_range(state.selection()),
                            std::nullopt, pattern,
                            view.tab,     other_geometry()};
    PaneFrame other{{},
                    CaretView{state.text().position_of(state.selection().caret), result.caret.shape,
                              state.caret_affinity()},
                    state.scroll().first_visible,
                    state.vim_text().line_count(),
                    state.scroll().horizontal,
                    state.display(),
                    {},
                    result.tabs.at(position)};
    // 問いの答えを待つ文書は本文を読まない（操作中の枠と同じ・ADR 0140 の決定 2）。
    const bool pending = display_pending(state.display_inquiry());
    std::optional<TextLayoutFailure> failure;
    if (!pending && state.display() == core::DisplayForm::grid && other_geometry().width > 0)
    {
        GridTally tally;
        failure = grid_visible_rows(source, passive_syntax_cache(), other.grid, tally);
    }
    else if (!pending)
    {
        // もう 1 つの枠は操作中の枠と別の側の覚えを使う（ADR 0156 の決定 9）。
        std::size_t lexed = 0;
        auto lines = visible_lines(source, passive_syntax_cache(), lexed);
        failure = lines ? std::nullopt : std::optional{lines.error()};
        other.lines = std::move(lines).value_or(std::vector<LineView>{});
    }
    result.layout_failure = result.layout_failure.has_value() ? result.layout_failure : failure;
    result.other = std::move(other);
}
} // namespace nenenib::application
