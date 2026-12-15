// scope `--text-drag` の契約（#2186 の段 1・採用案 docs/design/2026-12-10-drag-selected-text.md）。
// 選んだ文字をマウスで掴んで動かす意図の列（HoldText → DragText → DropText / CancelTextDrag）を
// 流し、保存したバイト列・undo 1 回・落とした後の選択・クリップボードとレジスタに触れないこと・
// オフで今のクリックと変わらないことを縛る。替え玉の文字組みは 1 升 10 画素・全角 2 升・幅 0 の
// 結合文字は 0 升で、x は本文の左端からの画素、row は画面行。落とす位置の計算は core の
// text_dropped の 1 本で、その純関数も直に縛る。
#include "CancelTextDrag.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "Column.hpp"
#include "ComposeText.hpp"
#include "Composition.hpp"
#include "DisplayForm.hpp"
#include "DragText.hpp"
#include "DropText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "EditsFit.hpp"
#include "ExResult.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "HoldText.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "PaneFrame.hpp"
#include "PlaceCaret.hpp"
#include "PointText.hpp"
#include "PointerClicks.hpp"
#include "PreviewPlacement.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "SetPreviewPlacement.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextDragPhase.hpp"
#include "TextDropKind.hpp"
#include "TextDropping.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "TextViewGeometry.hpp"
#include "TogglePreview.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view text_path = "C:\\work\\note.txt";

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

[[nodiscard]] core::TextPosition at(std::size_t line, std::size_t column)
{
    return core::TextPosition{core::LineNumber{line}, core::Column{column}};
}

void open_at(Editing &editing, std::string body)
{
    editing.files().hold_at(std::string(text_path), Bytes{std::move(body)});
    applied(editing.controller(), app::OpenDocument{path_of(text_path)});
    applied(editing.controller(), app::VisibleLines{5, core::TextViewGeometry{400, 20, 96}});
}

[[nodiscard]] std::string saved(Editing &editing)
{
    applied(editing.controller(), app::SaveDocument{path_of(text_path), core::TextEncoding::utf8});
    return editing.files().written();
}

void select(app::EditorController &controller, core::TextPosition anchor, core::TextPosition caret)
{
    applied(controller, app::PlaceCaret{anchor, core::SelectionAnchoring::collapse});
    applied(controller, app::PlaceCaret{caret, core::SelectionAnchoring::extend});
}

[[nodiscard]] app::PointText point(float x, std::int64_t row)
{
    return app::PointText{x, row, core::SelectionAnchoring::extend, app::PointerClicks::single};
}

void hold(app::EditorController &controller, float x, std::int64_t row)
{
    applied(controller, app::HoldText{app::PointText{x, row, core::SelectionAnchoring::collapse,
                                                     app::PointerClicks::single}});
}

// 押した点と離した点（越えた後の動きは離した点へ 1 つ）と、離した瞬間の Ctrl。
struct Gesture
{
    float from_x;
    std::int64_t from_row;
    float to_x;
    std::int64_t to_row;
    core::TextDropKind kind = core::TextDropKind::move;
};

void dragged(app::EditorController &controller, const Gesture &gesture)
{
    hold(controller, gesture.from_x, gesture.from_row);
    applied(controller, app::DragText{point(gesture.to_x, gesture.to_row), gesture.kind});
    applied(controller, app::DropText{point(gesture.to_x, gesture.to_row), gesture.kind});
}

[[nodiscard]] std::string copied(Editing &editing)
{
    applied(editing.controller(), app::ClipboardAction{app::ClipboardOperation::copy});
    return editing.clipboard().read().value_or("");
}

// 1 つの文書で選んで動かした後のバイト列（first）と、落とした後に選んでいる文字（second）。
[[nodiscard]] std::pair<std::string, std::string>
moved(std::string body, std::pair<core::TextPosition, core::TextPosition> selected,
      const Gesture &gesture)
{
    Editing editing;
    open_at(editing, std::move(body));
    auto &controller = editing.controller();
    select(controller, selected.first, selected.second);
    dragged(controller, gesture);
    std::string after = saved(editing);
    return {std::move(after), copied(editing)};
}

// 受け入れ条件: 前へ・後ろへ・行をまたぐ・全角・結合文字・CRLF・文書の頭と尻・複写。
void verify_byte_cases()
{
    const auto back = moved("abc def\n", {at(1, 5), at(1, 8)}, {45, 0, 0, 0});
    expect(back.first == "defabc \n" && back.second == "def",
           "moving a word to the front gives the bytes and keeps the word selected");
    const auto forward = moved("abc\ndef\nghi\n", {at(1, 2), at(1, 4)}, {13, 0, 10, 2});
    expect(forward.first == "a\ndef\ngbchi\n" && forward.second == "bc",
           "moving forward over lines puts the text where the pointer was");
    const auto across = moved("abc\ndef\nghi\n", {at(1, 3), at(2, 2)}, {23, 0, 30, 2});
    expect(across.first == "abef\nghic\nd\n" && across.second == "c\nd",
           "a selection with a line break moves as a whole");
    const auto wide = moved("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE6\x96\x87\n",
                            {at(1, 2), at(1, 4)}, {25, 0, 80, 0});
    expect(wide.first == "\xE6\x97\xA5\xE3\x81\xAE\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x96\x87\n" &&
               wide.second == "\xE6\x9C\xAC\xE8\xAA\x9E",
           "full-width characters move by whole characters");
    const auto combined = moved("cafe\xCC\x81 x\n", {at(1, 4), at(1, 6)}, {33, 0, 60, 0});
    expect(combined.first == "caf xe\xCC\x81\n" && combined.second == "e\xCC\x81",
           "a combining accent moves with its base character");
    const auto crlf = moved("ab\r\ncd\r\n", {at(1, 1), at(2, 1)}, {3, 0, 20, 1});
    expect(crlf.first == "cdab\r\n\r\n" && crlf.second == "ab\r\n",
           "a CRLF line break moves whole and the other CRLF stays");
    const auto head = moved("abc\nxyz", {at(2, 1), at(2, 4)}, {13, 1, 0, 0});
    expect(head.first == "xyzabc\n", "dropping at the start of the document");
    const auto tail = moved("abc\nxyz", {at(1, 1), at(1, 4)}, {13, 0, 30, 1});
    expect(tail.first == "\nxyzabc", "dropping at the end of the document");
    const auto copy =
        moved("abc def\n", {at(1, 1), at(1, 4)}, {13, 0, 70, 0, core::TextDropKind::copy});
    expect(copy.first == "abc defabc\n" && copy.second == "abc",
           "Ctrl at the release copies and selects the copy");
    const auto copy_back =
        moved("abc def\n", {at(1, 5), at(1, 8)}, {45, 0, 0, 0, core::TextDropKind::copy});
    expect(copy_back.first == "defabc def\n" && copy_back.second == "def",
           "a copy before the selection leaves the original in place");
}

// 受け入れ条件: 選択の中・元と同じ所（始まりと終わり）・枠の外へ落としても何も変えず、選択は残る。
void verify_unchanged_drops()
{
    const auto inside = moved("abc def\n", {at(1, 1), at(1, 8)}, {13, 0, 25, 0});
    expect(inside.first == "abc def\n" && inside.second == "abc def",
           "dropping inside the selection changes nothing and keeps the selection");
    const auto start = moved("abc def\n", {at(1, 5), at(1, 8)}, {45, 0, 40, 0});
    const auto end = moved("abc def\n", {at(1, 5), at(1, 8)}, {45, 0, 70, 0});
    expect(start.first == "abc def\n" && end.first == "abc def\n" && start.second == "def" &&
               end.second == "def",
           "dropping at either edge of the selection is the same place");
    const auto copy_inside =
        moved("abc def\n", {at(1, 1), at(1, 8)}, {13, 0, 25, 0, core::TextDropKind::copy});
    expect(copy_inside.first == "abc def\n", "a copy into the selection changes nothing either");
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 45, 0);
    applied(controller, app::DragText{std::nullopt, core::TextDropKind::move});
    expect(!controller.frame().text_drop.has_value(),
           "outside the pane being edited no drop mark is shown");
    applied(controller, app::DropText{std::nullopt, core::TextDropKind::move});
    expect(saved(editing) == "abc def\n" && copied(editing) == "def",
           "releasing outside the pane being edited changes nothing");
}

// 受け入れ条件: Esc（CancelTextDrag）は何も変えず、選択は残る。その後の離しは何もしない。
void verify_cancel()
{
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 45, 0);
    applied(controller, app::DragText{point(0, 0), core::TextDropKind::move});
    expect(controller.text_drag_phase() == app::TextDragPhase::dragging,
           "moving past the drag distance grabs the text");
    applied(controller, app::CancelTextDrag{});
    expect(!controller.text_drag_phase().has_value() && !controller.frame().text_drop.has_value(),
           "Esc ends the grab and hides the drop mark");
    applied(controller, app::DropText{point(0, 0), core::TextDropKind::move});
    expect(saved(editing) == "abc def\n" && copied(editing) == "def",
           "Esc changes nothing and keeps the selection");
}

// 受け入れ条件: 移動は undo 1 回で戻り、redo 1 回でまた動く。クリップボードとレジスタに触れない。
void verify_one_undo()
{
    Editing editing;
    open_at(editing, "abc\ndef\nghi\n");
    auto &controller = editing.controller();
    select(controller, at(1, 3), at(2, 2));
    dragged(controller, Gesture{23, 0, 30, 2});
    expect(editing.clipboard().writes() == 0 && editing.clipboard().reads() == 0 &&
               controller.vim_state().unnamed_register.value().text.empty(),
           "a move touches neither the clipboard nor the Vim registers");
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    expect(saved(editing) == "abc\ndef\nghi\n", "one undo takes the whole move back");
    applied(controller, app::HistoryAction{core::HistoryDirection::redo});
    expect(saved(editing) == "abef\nghic\nd\n", "one redo moves it again");
}

// 落とす位置の印は掴んだ後だけ frame に載り、種類は今の Ctrl。落とせば消える。
void verify_drop_mark()
{
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 45, 0);
    expect(controller.text_drag_phase() == app::TextDragPhase::held &&
               !controller.frame().text_drop.has_value(),
           "a press on the selection only holds it and shows no mark yet");
    applied(controller, app::DragText{point(20, 0), core::TextDropKind::copy});
    const auto mark = controller.frame().text_drop;
    expect(mark.has_value() && mark.value().position == at(1, 3) &&
               mark.value().kind == core::TextDropKind::copy,
           "after the drag distance the mark is at the boundary under the pointer");
    applied(controller, app::DropText{point(20, 0), core::TextDropKind::move});
    expect(!controller.text_drag_phase().has_value() && !controller.frame().text_drop.has_value(),
           "the mark goes away after the drop");
    expect(saved(editing) == "abdefc \n", "the kind at the release decides move or copy");
}

// 受け入れ条件: 選択の上で押して動かさずに離したら、今のクリックと同じく選択が外れる。選択の外の
// 押しは掴まない。
void verify_click_on_selection()
{
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 53, 0);
    applied(controller, app::DropText{point(53, 0), core::TextDropKind::move});
    expect(controller.frame().caret.position == at(1, 6) && copied(editing).empty(),
           "a click without moving clears the selection and places the caret");
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 13, 0);
    expect(!controller.text_drag_phase().has_value() && copied(editing).empty() &&
               controller.frame().caret.position == at(1, 2),
           "a press outside the selection is a plain click");
}

// 受け入れ条件: オフなら今の振る舞いと 1 つも変わらない。Vim のモードでは掴まない（仮の決め 1）。
void verify_switched_off()
{
    auto settings = core::default_editor_settings();
    settings = core::feature_set(settings, core::EditorFeature::drag_drop, false);
    Editing editing(std::optional<core::EditorSettings>{settings});
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 53, 0);
    expect(!controller.text_drag_phase().has_value() &&
               controller.frame().caret.position == at(1, 6) && copied(editing).empty(),
           "switched off, a press on the selection is a plain click");
    applied(controller, app::DragText{point(0, 0), core::TextDropKind::move});
    applied(controller, app::DropText{point(0, 0), core::TextDropKind::move});
    expect(saved(editing) == "abc def\n", "switched off, drags and drops change nothing");
    expect(core::feature_cost(core::EditorFeature::drag_drop).name == "dragdrop" &&
               core::feature_cost(core::EditorFeature::drag_drop).default_on,
           "the switch is features=dragdrop and on by default");
    expect(core::command_completions("set dr") == std::vector<std::string>{"set dragdrop"},
           "completion lists the dragdrop switch");

    Editing vim;
    open_at(vim, "abc def\n");
    select(vim.controller(), at(1, 5), at(1, 8));
    applied(vim.controller(), app::SelectEditMode{core::EditMode::vim});
    hold(vim.controller(), 53, 0);
    expect(!vim.controller().text_drag_phase().has_value(),
           "in Vim mode a press never grabs text in stage 1");
}

// 掴んだ後に本文が変わったら落とさない（掴んだ区間が今の本文の区間ではない）。
void verify_stale_grab()
{
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 45, 0);
    applied(controller, app::DragText{point(0, 0), core::TextDropKind::move});
    applied(controller, app::InsertText{"X"});
    applied(controller, app::DropText{point(0, 0), core::TextDropKind::move});
    expect(saved(editing) == "abc X\n", "a grab whose text changed drops nothing");
}

// レビュー m1: 落とす位置はクリックの正本 placed_caret を通る。替え玉の文字組みは幅 0 の結合文字の
// 升の上を基底の文字と結合の間の桁で返すので、落とすのはその文字の先頭（文字の途中へ入らない）。
void verify_placed_drop()
{
    const auto accent = moved("ab e\xCC\x81x\n", {at(1, 1), at(1, 3)}, {5, 0, 40, 0});
    expect(accent.first == " abe\xCC\x81x\n" && accent.second == "ab",
           "a drop between a letter and its accent lands before the letter");
    const auto voiced =
        moved("ab \xE3\x81\x8B\xE3\x82\x99z\n", {at(1, 1), at(1, 3)}, {5, 0, 50, 0});
    expect(voiced.first == " ab\xE3\x81\x8B\xE3\x82\x99z\n" && voiced.second == "ab",
           "a drop between kana and its voicing mark lands before the kana");
    Editing editing;
    open_at(editing, "ab e\xCC\x81x\n");
    auto &controller = editing.controller();
    select(controller, at(1, 1), at(1, 3));
    hold(controller, 5, 0);
    applied(controller, app::DragText{point(40, 0), core::TextDropKind::move});
    const auto mark = controller.frame().text_drop;
    expect(mark.has_value() && mark.value().position == at(1, 4),
           "the drop mark is drawn where the text will land");
}

// レビュー m4-1・2: undo の後のキャレットと選択・未保存の印。落とすと未保存になり、undo 1 回で
// 保存した時点へ戻る。通常モードの Ctrl+Z は戻した区間の終わりにキャレットを置く（D82）。
void verify_undo_state()
{
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    dragged(controller, Gesture{45, 0, 0, 0});
    expect(controller.frame().document.save_state == core::SaveState::modified,
           "a drop marks the document unsaved");
    const auto undone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    expect(controller.text().text() == "abc def\n" &&
               undone.document.save_state == core::SaveState::saved &&
               undone.caret.position == at(1, 8) && copied(editing).empty(),
           "one undo restores the bytes, the saved mark and a caret at the end of the range");
    const auto redone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::redo});
    expect(controller.text().text() == "defabc \n" &&
               redone.document.save_state == core::SaveState::modified,
           "one redo moves the text again and marks it unsaved");
}

[[nodiscard]] const app::PaneFrame *other_pane(const app::EditorFrame &frame)
{
    return frame.other.has_value() ? std::get_if<app::PaneFrame>(&frame.other.value()) : nullptr;
}

// もう 1 つの枠のキャレットが caret か。
[[nodiscard]] bool other_at(const app::EditorFrame &frame, core::TextPosition caret)
{
    const auto *other = other_pane(frame);
    return other != nullptr && other->caret.position == caret;
}

constexpr std::string_view nine_lines = "aa\nbb\ncc\ndd\nee\nff\ngg\nhh\nii\n";

// 5 行目の 2 桁目にキャレットとマーク c を置いたもう 1 つの枠を作り、通常モードへ戻す。
void split_on_line_five(Editing &editing)
{
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{7, core::TextViewGeometry{400, 20, 96}});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    vim_replay(controller, "5Glmc");
    static_cast<void>(controller.apply(app::SplitPane{core::SplitLayout::vertical}));
    applied(controller, app::SelectEditMode{core::EditMode::ordinary});
    applied(controller, app::PlaceCaret{at(1, 1), core::SelectionAnchoring::collapse});
}

// 掴んだ語を 5 行目をまたいで後ろへ、または前へ動かしたときのもう 1 つの枠とマーク c。
[[nodiscard]] bool kept_other_pane(std::pair<core::TextPosition, core::TextPosition> selected,
                                   const Gesture &gesture)
{
    Editing editing;
    open_at(editing, std::string(nine_lines));
    split_on_line_five(editing);
    auto &controller = editing.controller();
    if (!other_at(controller.frame(), at(5, 2)))
    {
        return false;
    }
    select(controller, selected.first, selected.second);
    dragged(controller, gesture);
    const bool dropped = controller.text().text() != nine_lines;
    const bool kept = other_at(controller.frame(), at(5, 2));
    const auto undone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    const auto redone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::redo});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    vim_replay(controller, "gg`c");
    return dropped && kept && other_at(undone, at(5, 2)) && other_at(redone, at(5, 2)) &&
           controller.frame().caret.position == at(5, 2);
}

// レビュー m4-3: 同じ文書を見ているもう 1 つの枠とマークは、消すと入れるの編集ごとに写る（畳んだ 1
// 区間の端へ寄らない）。前へ動かす（入れる → 消す）形も後ろへ動かす（消す → 入れる）形も、undo と
// redo の後も同じ字に残る。
void verify_other_pane_and_marks()
{
    expect(kept_other_pane({at(4, 1), at(4, 3)}, Gesture{5, 3, 10, 5}),
           "moving forward keeps the other pane and the mark on their character");
    expect(kept_other_pane({at(6, 1), at(6, 3)}, Gesture{5, 5, 10, 3}),
           "moving backward keeps the other pane and the mark on their character");
}

// レビュー m4-4: 掴みかけの間に本文が変わってから離すと、今のクリック（押した所へキャレット）に
// なり、何も落とさない。
void verify_held_change()
{
    Editing editing;
    open_at(editing, "abc def\n");
    auto &controller = editing.controller();
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 53, 0);
    applied(controller, app::InsertText{"X"});
    applied(controller, app::DropText{point(53, 0), core::TextDropKind::move});
    expect(!controller.text_drag_phase().has_value() && controller.text().text() == "abc X\n" &&
               controller.frame().caret.position == at(1, 6) && copied(editing).empty(),
           "a held grab whose text changed ends as a plain click");
}

// note.md を開き、本文の 1 行目の 5〜8 桁目（def）を選んだ所。
void selected_markdown(Editing &editing)
{
    constexpr std::string_view note = "C:\\work\\note.md";
    editing.files().hold_at(std::string(note), Bytes{std::string("abc def\n")});
    applied(editing.controller(), app::OpenDocument{path_of(note)});
    applied(editing.controller(), app::VisibleLines{5, core::TextViewGeometry{400, 20, 96}});
    select(editing.controller(), at(1, 5), at(1, 8));
}

void full_preview(app::EditorController &controller)
{
    applied(controller, app::TogglePreview{});
    applied(controller, app::SetPreviewPlacement{app::PreviewPlacement::full});
}

// 仮の決め 1・7: 選択が無い・変換中・格子・全面プレビュー・選択の終わりより後の押しは掴まない。
void verify_refused_grabs()
{
    const auto grabbed = [](const std::function<void(Editing &)> &prepare, float x)
    {
        Editing editing;
        open_at(editing, "abc def\n");
        select(editing.controller(), at(1, 1), at(1, 4));
        prepare(editing);
        hold(editing.controller(), x, 0);
        return editing.controller().text_drag_phase().has_value();
    };
    const auto none = [](Editing &) {};
    expect(grabbed(none, 13) && !grabbed(none, 53), "a press after the selection end is a click");
    expect(!grabbed(
               [](Editing &editing)
               {
                   applied(editing.controller(),
                           app::PlaceCaret{at(1, 2), core::SelectionAnchoring::collapse});
               },
               13),
           "without a selection nothing is grabbed");
    expect(!grabbed(
               [](Editing &editing)
               {
                   applied(editing.controller(),
                           app::ComposeText{core::Composition{"x", {}, core::Offset{0}}});
               },
               13),
           "a composition in progress grabs nothing");
    expect(!grabbed([](Editing &editing)
                    { applied(editing.controller(), app::SelectDisplay{core::DisplayForm::grid}); },
                    13),
           "the grid display grabs nothing");
    Editing preview;
    selected_markdown(preview);
    full_preview(preview.controller());
    hold(preview.controller(), 45, 0);
    expect(!preview.controller().text_drag_phase().has_value(), "the full preview grabs nothing");
}

// 掴んだ後に掴んだ時の前提（モード・変換・表示・文書・選択）が変わったら、次の動きで掴みを捨てる。
void verify_drag_goes_stale()
{
    const auto dropped = [](const std::function<void(app::EditorController &)> &change)
    {
        Editing editing;
        open_at(editing, "abc def\n");
        auto &controller = editing.controller();
        select(controller, at(1, 5), at(1, 8));
        hold(controller, 45, 0);
        change(controller);
        applied(controller, app::DragText{point(0, 0), core::TextDropKind::move});
        const bool ended = !controller.text_drag_phase().has_value();
        applied(controller, app::DropText{point(0, 0), core::TextDropKind::move});
        applied(controller, app::SwitchTab{0});
        return ended && controller.text().text() == "abc def\n";
    };
    expect(dropped([](app::EditorController &controller)
                   { applied(controller, app::SelectEditMode{core::EditMode::vim}); }),
           "switching to Vim drops the grab");
    expect(dropped(
               [](app::EditorController &controller)
               {
                   applied(controller,
                           app::ComposeText{core::Composition{"x", {}, core::Offset{0}}});
               }),
           "a composition drops the grab");
    expect(dropped([](app::EditorController &controller)
                   { applied(controller, app::SelectDisplay{core::DisplayForm::grid}); }),
           "the grid display drops the grab");
    expect(dropped([](app::EditorController &controller) { applied(controller, app::NewTab{}); }),
           "another tab drops the grab");
    expect(
        dropped(
            [](app::EditorController &controller)
            { applied(controller, app::PlaceCaret{at(1, 7), core::SelectionAnchoring::extend}); }),
        "a changed selection drops the grab");
}

// 掴みかけ（越えていない）の離し: 全面プレビューが開いていれば何もせず、枠の外の離しは押した所へ
// キャレットを置くだけ。
void verify_held_release()
{
    Editing preview;
    selected_markdown(preview);
    auto &controller = preview.controller();
    hold(controller, 45, 0);
    full_preview(controller);
    applied(controller, app::DropText{point(45, 0), core::TextDropKind::move});
    expect(!controller.text_drag_phase().has_value() && controller.text().text() == "abc def\n" &&
               controller.frame().caret.position == at(1, 8),
           "a held release under the full preview only ends the grab");
    Editing editing;
    open_at(editing, "abc def\n");
    select(editing.controller(), at(1, 5), at(1, 8));
    hold(editing.controller(), 53, 0);
    applied(editing.controller(), app::DropText{std::nullopt, core::TextDropKind::move});
    expect(editing.controller().frame().caret.position == at(1, 6) && copied(editing).empty(),
           "a held release outside the pane places the caret where it was pressed");
}

// 仮の決め 7: 巨大な行の上では掴まず、巨大な行の上へは落とさない。表示の問いの間も掴まない。
void verify_giant_line_drag()
{
    Editing editing;
    open_at(editing, "abc def\n" + std::string(20000, 'x') + "\n");
    auto &controller = editing.controller();
    select(controller, at(2, 1), at(2, 4));
    hold(controller, 5, 1);
    expect(!controller.text_drag_phase().has_value(), "the display question grabs nothing");
    applied(controller, app::SelectDisplay{core::DisplayForm::text});
    select(controller, at(2, 1), at(2, 4));
    hold(controller, 5, 1);
    expect(!controller.text_drag_phase().has_value(), "a giant line grabs nothing");
    select(controller, at(1, 5), at(1, 8));
    hold(controller, 45, 0);
    applied(controller, app::DragText{point(5, 1), core::TextDropKind::move});
    expect(controller.text_drag_phase() == app::TextDragPhase::dragging &&
               !controller.frame().text_drop.has_value(),
           "over a giant line the grab shows no drop mark");
    applied(controller, app::DropText{point(5, 1), core::TextDropKind::move});
    expect(controller.text().text().starts_with("abc def\nxxx"),
           "a drop on a giant line changes nothing");
}

// core の text_dropped（純関数）: 区間の端と中・空の区間は値なし、編集の列は本文の順。
void verify_pure_plan()
{
    const core::OffsetRange grabbed{core::Offset{2}, core::Offset{5}};
    expect(!core::text_dropped(grabbed, "cde", core::Offset{2}, core::TextDropKind::move) &&
               !core::text_dropped(grabbed, "cde", core::Offset{4}, core::TextDropKind::move) &&
               !core::text_dropped(grabbed, "cde", core::Offset{5}, core::TextDropKind::copy) &&
               !core::text_dropped(core::OffsetRange{core::Offset{2}, core::Offset{2}}, "",
                                   core::Offset{0}, core::TextDropKind::move),
           "the edges, the inside and an empty range give no drop");
    const auto forward =
        core::text_dropped(grabbed, "cde", core::Offset{7}, core::TextDropKind::move);
    expect(forward.has_value() && forward.value().pieces.size() == 2 &&
               forward.value().pieces.front().range == grabbed &&
               forward.value().pieces.back().range.begin == core::Offset{7} &&
               forward.value().selection == core::Selection{core::Offset{4}, core::Offset{7}},
           "a forward move removes first and selects before the drop point");
    const auto back = core::text_dropped(grabbed, "cde", core::Offset{0}, core::TextDropKind::move);
    // 文書の上限は行コメントと同じ edits_fit の 1
    // 本。移動は大きさを変えないので文書の大きさちょうどで
    // 収まり、複写は増えた分を上限と比べる（ちょうどは収まり、1 バイト超は断る）。
    const core::TextBuffer text = buffer_of("abcdefgh");
    const auto copy = core::text_dropped(grabbed, "cde", core::Offset{7}, core::TextDropKind::copy);
    expect(forward.has_value() && core::edits_fit(text, forward.value().pieces, 8) &&
               copy.has_value() && core::edits_fit(text, copy.value().pieces, 11) &&
               !core::edits_fit(text, copy.value().pieces, 10),
           "a move fits at the document size and a copy is measured against the limit");
    expect(back.has_value() && back.value().pieces.front().range.begin == core::Offset{0} &&
               back.value().selection == core::Selection{core::Offset{0}, core::Offset{3}},
           "a backward move inserts first and selects from the drop point");
}
} // namespace

void verify_text_drag_scope()
{
    verify_pure_plan();
    verify_byte_cases();
    verify_unchanged_drops();
    verify_cancel();
    verify_one_undo();
    verify_drop_mark();
    verify_click_on_selection();
    verify_switched_off();
    verify_stale_grab();
    verify_placed_drop();
    verify_undo_state();
    verify_other_pane_and_marks();
    verify_held_change();
    verify_refused_grabs();
    verify_drag_goes_stale();
    verify_held_release();
    verify_giant_line_drag();
}
} // namespace nenenib::tests
