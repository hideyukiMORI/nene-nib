// Vim のモードのマウスの選択（#2188・D162 の (1)・FR-003）と Ctrl+Z /
// Ctrl+Shift+Z。替え玉の文字組み は 1 升 10 画素・全角 2 升・幅 0 の結合文字は 0 升で、x
// は本文の左端からの画素。押しは collapse の PointText、ドラッグと Shift+クリックは extend の
// PointText（ui が送るのと同じ形）。マウスで選んだ VISUAL
// に鍵を打った結果を、鍵で同じ範囲を選んで同じ鍵を打った結果と比べる。
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "Column.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "PlaceCaret.hpp"
#include "PointText.hpp"
#include "PointerClicks.hpp"
#include "PointerShape.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "TextViewGeometry.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegisterKind.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
using namespace nenenib::core;
using namespace nenenib::application;

// 1 行目は語と空白、2 行目は空行、3 行目は全角、4 行目は結合文字（e + U+0301 で 1 文字）、5 行目は
// 幅 40 升で折り返す 50 文字の行（画面の 5 行目と 6 行目）。
constexpr std::string_view sample = "foo bar  baz\n\n\xE6\x97\xA5\xE6\x9C\xAC "
                                    "\xE3\x81\x8B\xE3\x81\xAA\ncafe\xCC\x81 x\n"
                                    "01234567890123456789012345678901234567890123456789";

void prepare(EditorController &controller)
{
    static_cast<void>(controller.apply(InsertText{std::string(sample)}));
    static_cast<void>(controller.apply(
        PlaceCaret{TextPosition{LineNumber{1}, Column{1}}, SelectionAnchoring::collapse}));
    static_cast<void>(controller.apply(VisibleLines{8, TextViewGeometry{400, 20, 96}}));
    static_cast<void>(controller.apply(SelectEditMode{EditMode::vim}));
}

// 升 cell の左寄り（押しの境目が次の文字へ寄らない・全角の右半分は cell を 1 つ進める）。
[[nodiscard]] float at_cell(std::int64_t cell)
{
    constexpr float cell_width = 10.0F;
    return (static_cast<float>(cell) * cell_width) + (cell_width / 4.0F);
}

void press(EditorController &controller, std::int64_t row, std::int64_t cell,
           PointerClicks clicks = PointerClicks::single)
{
    static_cast<void>(
        controller.apply(PointText{at_cell(cell), row, SelectionAnchoring::collapse, clicks}));
}

void drag(EditorController &controller, std::int64_t row, std::int64_t cell)
{
    static_cast<void>(controller.apply(PointText{at_cell(cell), row, SelectionAnchoring::extend,
                                                 PointerClicks::single, PointerShape::characters}));
}

// ドラッグの PointText（押しの回数と Alt の形を添える・ui の extend_text と同じ形）。
[[nodiscard]] PointText dragged_to(std::int64_t row, std::int64_t cell, PointerClicks clicks,
                                   PointerShape shape)
{
    return PointText{at_cell(cell), row, SelectionAnchoring::extend, clicks, shape};
}

// マウスの押しとドラッグの 1 本（押した点・離した点・押しの回数・形）。
struct Gesture
{
    std::int64_t from_row;
    std::int64_t from_cell;
    std::int64_t to_row;
    std::int64_t to_cell;
    PointerClicks clicks;
    PointerShape shape;
    std::string_view keys;
    VimMode mode;
};

void gesture(EditorController &controller, const Gesture &line)
{
    press(controller, line.from_row, line.from_cell);
    if (line.clicks != PointerClicks::single)
    {
        press(controller, line.from_row, line.from_cell, line.clicks);
    }
    static_cast<void>(
        controller.apply(dragged_to(line.to_row, line.to_cell, line.clicks, line.shape)));
}

// 本文・無名レジスタ・キャレット・モード（鍵で選んだときと比べる値）。
[[nodiscard]] std::string observed(EditorController &controller)
{
    const auto frame = controller.frame();
    const auto &unnamed = controller.vim_state().unnamed_register.value();
    return whole_vim_body(controller) + "|" + unnamed.text + vim_register_kind(unnamed) + "|" +
           std::to_string(frame.caret.position.line.value) + ":" +
           std::to_string(frame.caret.position.column.value) + "|" +
           std::to_string(static_cast<int>(frame.vim_mode));
}

// 範囲の種類 3（v・V・矩形）× 本文の形（全角・結合文字・行末・空の行・折り返し）。keys は同じ
// 範囲を鍵で選ぶ列（1 行目の 1 桁目から打つ）。
constexpr std::array<Gesture, 12> gestures{{
    {0, 1, 0, 5, PointerClicks::single, PointerShape::characters, "lv4l", VimMode::visual},
    {0, 4, 1, 3, PointerClicks::single, PointerShape::characters, "4lvj", VimMode::visual},
    {2, 0, 2, 3, PointerClicks::single, PointerShape::characters, "jjvl", VimMode::visual},
    {3, 0, 3, 3, PointerClicks::single, PointerShape::characters, "3jv3l", VimMode::visual},
    {0, 9, 0, 30, PointerClicks::single, PointerShape::characters, "9lv$", VimMode::visual},
    {3, 5, 0, 10, PointerClicks::single, PointerShape::characters, "3j5lvkkk5l", VimMode::visual},
    {4, 5, 5, 2, PointerClicks::single, PointerShape::characters, "4j5lv37l", VimMode::visual},
    {0, 2, 2, 2, PointerClicks::triple, PointerShape::characters, "2lVjj", VimMode::visual_line},
    {1, 0, 3, 0, PointerClicks::triple, PointerShape::characters, "jVjj", VimMode::visual_line},
    {0, 1, 3, 5, PointerClicks::single, PointerShape::block, "l<C-v>3j4l", VimMode::visual_block},
    {2, 2, 3, 2, PointerClicks::single, PointerShape::block, "jjl<C-v>j", VimMode::visual_block},
    {0, 0, 2, 3, PointerClicks::single, PointerShape::block, "<C-v>jjl", VimMode::visual_block},
}};

constexpr std::array<std::string_view, 7> operations{
    {"d", "y", "cZ<Esc>", ">", "IQ<Esc>", "AQ<Esc>", "<Esc>gvy"}};

// 行末を越えたドラッグの A は鍵の v$ と違う（Vim の測定: v$A は最後の文字の手前・マウスは最後の
// 文字の後ろ）。この組だけは verify_past_end_append が測定の値と比べる。
[[nodiscard]] bool compared_with_keys(const Gesture &line, std::string_view operation)
{
    return line.keys != "9lv$" || operation != "AQ<Esc>";
}

// 1 つの手と 1 つの操作を、マウスの選択と鍵の選択で流して比べる。
void compare_with_keys(const Gesture &line, std::string_view operation)
{
    if (!compared_with_keys(line, operation))
    {
        return;
    }
    Editing by_mouse;
    prepare(by_mouse.controller());
    gesture(by_mouse.controller(), line);
    const bool entered = by_mouse.controller().frame().vim_mode == line.mode;
    vim_replay(by_mouse.controller(), operation);
    Editing by_keys;
    prepare(by_keys.controller());
    vim_replay(by_keys.controller(), line.keys);
    vim_replay(by_keys.controller(), operation);
    const std::string message =
        "a mouse selection acts like the same selection made with keys: " + std::string(line.keys) +
        " then " + std::string(operation) + " -> " + observed(by_mouse.controller()) + " vs " +
        observed(by_keys.controller());
    expect(entered && observed(by_mouse.controller()) == observed(by_keys.controller()),
           message.c_str());
}

void verify_same_as_keys()
{
    for (const Gesture &line : gestures)
    {
        for (const std::string_view operation : operations)
        {
            compare_with_keys(line, operation);
        }
    }
}

// 行末を越えたドラッグの A は最後の文字の後ろに足す（Vim 9.1 の測定・#2188）。
void verify_past_end_append()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    press(controller, 0, 9);
    drag(controller, 0, 30);
    vim_replay(controller, "AQ<Esc>");
    expect(whole_vim_body(controller).starts_with("foo bar  bazQ\n") &&
               controller.frame().caret.position == TextPosition{LineNumber{1}, Column{13}},
           "A on a drag past the line end appends after the last character like Vim");
}

// 動かさずに離した押し（同じ文字の上の動き）は移動だけで VISUAL に入らない。
void verify_still_press()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    press(controller, 0, 4);
    drag(controller, 0, 4);
    expect(controller.frame().vim_mode == VimMode::normal &&
               controller.frame().caret.position == TextPosition{LineNumber{1}, Column{5}},
           "a press that stays on its character only moves the caret");
    drag(controller, 0, 6);
    expect(controller.frame().vim_mode == VimMode::visual, "moving to another character starts v");
    drag(controller, 0, 4);
    expect(controller.frame().vim_mode == VimMode::visual,
           "coming back onto the pressed character stays in VISUAL like Vim");
}

// Shift+クリック: NORMAL はキャレットから `v`、VISUAL は種類を変えずにキャレットの側を動かす。
void verify_shift_click()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    drag(controller, 0, 5);
    expect(controller.frame().vim_mode == VimMode::visual, "Shift+click in NORMAL starts v");
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "foo ba",
           "the selection runs from the caret to the clicked character");
    vim_replay(controller, "jVj");
    drag(controller, 0, 3);
    expect(controller.frame().vim_mode == VimMode::visual_line,
           "Shift+click in linewise VISUAL keeps it linewise");
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "foo bar  baz\n\n",
           "the caret end moves and the anchor stays (not the nearer end)");
}

// VISUAL の間のふつうのクリックは今のまま（VISUAL のまま押した所で選択を畳む・LinkCardTests の
// 見出しの跳びと同じ道）。そこからのドラッグは押した所を錨に選び直す。
void verify_click_in_visual()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "vj");
    press(controller, 0, 5);
    const auto clicked = controller.frame();
    expect(clicked.vim_mode == VimMode::visual &&
               clicked.caret.position == TextPosition{LineNumber{1}, Column{6}},
           "a plain click in VISUAL keeps VISUAL and collapses the selection at the click");
    drag(controller, 0, 8);
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "ar  ",
           "a drag after the click in VISUAL selects again from the pressed character");
}

// ダブルクリックの後のドラッグは語の単位（gvim の do_mouse）。
void verify_word_drag()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    press(controller, 0, 5);
    press(controller, 0, 5, PointerClicks::double_);
    static_cast<void>(
        controller.apply(dragged_to(0, 10, PointerClicks::double_, PointerShape::characters)));
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "bar  baz",
           "dragging forward after a double click extends to the end of the reached word");
    press(controller, 0, 5);
    press(controller, 0, 5, PointerClicks::double_);
    static_cast<void>(
        controller.apply(dragged_to(0, 1, PointerClicks::double_, PointerShape::characters)));
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "foo bar",
           "dragging backward keeps the whole clicked word and starts at the reached word");
}

// INSERT の中のドラッグは「挿入の VISUAL」で、操作の後に INSERT へ戻る（Vim の Ctrl_O）。
void verify_insert_drag()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "i");
    press(controller, 0, 1);
    drag(controller, 0, 5);
    expect(controller.frame().vim_mode == VimMode::visual, "a drag in INSERT enters VISUAL");
    vim_replay(controller, "d");
    expect(controller.frame().vim_mode == VimMode::insert,
           "the operator on the INSERT drag goes back to INSERT");
    vim_replay(controller, "Q<Esc>");
    expect(whole_vim_body(controller).starts_with("fQr  baz\n"),
           "typing after the operator inserts where the selection was");
}

// INSERT のドラッグの VISUAL の Esc は INSERT へ戻る（Vim の測定・Ctrl_O の VISUAL と同じ）。
void verify_insert_drag_escape()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "i");
    press(controller, 0, 1);
    drag(controller, 0, 3);
    const bool entered = controller.frame().vim_mode == VimMode::visual;
    vim_replay(controller, "<Esc>");
    expect(entered && controller.frame().vim_mode == VimMode::insert,
           "Esc in the INSERT drag's VISUAL goes back to INSERT like Vim");
}

// 押しは鍵ではない: 打ちかけのオペレータは捨て、マクロの録画に積まない。
void verify_drag_drops_waits()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "d");
    press(controller, 0, 1);
    drag(controller, 0, 5);
    expect(whole_vim_body(controller) == sample && controller.frame().vim_mode == VimMode::visual,
           "a drag after d deletes nothing and enters VISUAL");
    vim_replay(controller, "<Esc>qa");
    press(controller, 0, 1);
    drag(controller, 0, 5);
    vim_replay(controller, "yq");
    const auto index = vim_register_index(U'a').value_or(0);
    expect(controller.vim_state().registers.registers.at(index).value().text == "y",
           "a drag while recording a macro is not recorded");
}

// 通常モードは Alt の形を読まない（矩形の選択は #2156 の後）。
[[nodiscard]] std::string ordinary_dragged(PointerShape shape)
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(InsertText{std::string(sample)}));
    static_cast<void>(controller.apply(VisibleLines{8, TextViewGeometry{400, 20, 96}}));
    press(controller, 0, 1);
    static_cast<void>(controller.apply(dragged_to(2, 1, PointerClicks::single, shape)));
    static_cast<void>(controller.apply(ClipboardAction{ClipboardOperation::copy}));
    return editing.clipboard().read().value_or("");
}

void verify_ordinary_ignores_block()
{
    const auto characters = ordinary_dragged(PointerShape::characters);
    expect(!characters.empty() && ordinary_dragged(PointerShape::block) == characters,
           "an ordinary-mode Alt+drag still selects characters");
}

void verify_history_keys()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "x");
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::undo}));
    expect(whole_vim_body(controller) == sample && controller.frame().vim_mode == VimMode::normal,
           "Ctrl+Z in NORMAL is u");
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::redo}));
    expect(whole_vim_body(controller).starts_with("oo bar"), "Ctrl+Shift+Z in NORMAL is Ctrl-R");
    vim_replay(controller, "vl");
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::undo}));
    expect(whole_vim_body(controller) == sample && controller.frame().vim_mode == VimMode::normal,
           "Ctrl+Z in VISUAL leaves VISUAL and undoes instead of lowercasing");
    vim_replay(controller, "AQR");
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::undo}));
    expect(whole_vim_body(controller) == sample && controller.frame().vim_mode == VimMode::insert,
           "Ctrl+Z in INSERT closes the typed unit, undoes it and stays in INSERT");
    vim_replay(controller, "<Esc>2d");
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::redo}));
    expect(whole_vim_body(controller).find("QR") != std::string::npos &&
               controller.frame().vim_mode == VimMode::normal,
           "Ctrl+Shift+Z drops a waiting count and operator before redoing");
}
} // namespace

void verify_vim_mouse_scope()
{
    verify_same_as_keys();
    verify_past_end_append();
    verify_still_press();
    verify_shift_click();
    verify_click_in_visual();
    verify_word_drag();
    verify_insert_drag();
    verify_insert_drag_escape();
    verify_drag_drops_waits();
    verify_ordinary_ignores_block();
    verify_history_keys();
}
} // namespace nenenib::tests
