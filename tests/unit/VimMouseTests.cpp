// Vim のモードのマウスの選択（#2188・D162 の (1)・FR-003）と Ctrl+Z /
// Ctrl+Shift+Z。替え玉の文字組み は 1 升 10 画素・全角 2 升・幅 0 の結合文字は 0 升で、x
// は本文の左端からの画素。押しは collapse の PointText、Shift+クリックは extend の押し、ドラッグは
// extend の動き（PointerReach::extends・ui が送るのと同じ形）。マウスで選んだ VISUAL
// に鍵を打った結果を、鍵で同じ範囲を選んで同じ鍵を打った結果と比べる。
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "Column.hpp"
#include "ComposeText.hpp"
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
#include "PointerReach.hpp"
#include "PointerShape.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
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
#include <utility>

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
                                                 PointerClicks::single, PointerShape::characters,
                                                 PointerReach::extends}));
}

void shift_click(EditorController &controller, std::int64_t row, std::int64_t cell)
{
    static_cast<void>(controller.apply(
        PointText{at_cell(cell), row, SelectionAnchoring::extend, PointerClicks::single}));
}

// ドラッグの PointText（押しの回数と Alt の形を添える・ui の extend_text と同じ形）。
[[nodiscard]] PointText dragged_to(std::int64_t row, std::int64_t cell, PointerClicks clicks,
                                   PointerShape shape)
{
    return PointText{at_cell(cell), row,   SelectionAnchoring::extend,
                     clicks,        shape, PointerReach::extends};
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
    shift_click(controller, 0, 5);
    expect(controller.frame().vim_mode == VimMode::visual, "Shift+click in NORMAL starts v");
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "foo ba",
           "the selection runs from the caret to the clicked character");
    vim_replay(controller, "jVj");
    shift_click(controller, 0, 3);
    expect(controller.frame().vim_mode == VimMode::visual_line,
           "Shift+click in linewise VISUAL keeps it linewise");
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "foo bar  baz\n\n",
           "the caret end moves and the anchor stays (not the nearer end)");
}

// VISUAL の間のふつうのクリックは Vim と同じく NORMAL へ抜けてそこへ動く（D162・FR-003）。前の
// 選択は `gv` に残り、そこからのドラッグは押した字を錨に選び直す。
void verify_click_in_visual()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "vj");
    press(controller, 0, 5);
    const auto clicked = controller.frame();
    expect(clicked.vim_mode == VimMode::normal &&
               clicked.caret.position == TextPosition{LineNumber{1}, Column{6}},
           "a plain click in VISUAL leaves it for NORMAL and moves there like Vim");
    vim_replay(controller, "gvy");
    expect(controller.vim_state().unnamed_register.value().text == "foo bar  baz\n\n",
           "gv after the click selects the VISUAL the click left");
    press(controller, 0, 5);
    drag(controller, 0, 8);
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "ar  ",
           "a drag from a click selects from the pressed character");
}

// 終えた選択の種類・向き・矩形の `$`・打ちかけの回数とレジスタの名指しのどれでも、クリックは Esc と
// 同じ選択を `gv` と `'<` `'>` に残し、打ちかけは次の命令に効かない（#1885・Vim 9.1 の測定:
// どの形も NORMAL で押した字の上に居て、`x` は 1 文字だけを消す）。
void verify_click_ends_every_visual()
{
    constexpr std::array<std::string_view, 8> selections{
        {"lve", "$vbb", "lV", "lVjj", "l<C-v>3jl", "l<C-v>3j$", "lve3", "lve\"a"}};
    constexpr std::array<std::string_view, 3> readers{{"gvy", "gv<Esc>", ":'<,'>s/a/Q/g<CR>"}};
    for (const std::string_view keys : selections)
    {
        for (const std::string_view reader : readers)
        {
            Editing by_mouse;
            prepare(by_mouse.controller());
            vim_replay(by_mouse.controller(), keys);
            press(by_mouse.controller(), 0, 5);
            const auto clicked = by_mouse.controller().frame();
            vim_replay(by_mouse.controller(), reader);
            Editing by_keys;
            prepare(by_keys.controller());
            vim_replay(by_keys.controller(), keys);
            vim_replay(by_keys.controller(), "<Esc>");
            vim_replay(by_keys.controller(), reader);
            const std::string message =
                "a click leaves the same selection as Esc: " + std::string(keys) + " then " +
                std::string(reader) + " -> " + observed(by_mouse.controller()) + " vs " +
                observed(by_keys.controller());
            expect(clicked.vim_mode == VimMode::normal &&
                       clicked.caret.position == TextPosition{LineNumber{1}, Column{6}} &&
                       observed(by_mouse.controller()) == observed(by_keys.controller()),
                   message.c_str());
        }
        Editing removing;
        prepare(removing.controller());
        vim_replay(removing.controller(), keys);
        press(removing.controller(), 0, 5);
        vim_replay(removing.controller(), "x");
        expect(whole_vim_body(removing.controller()).starts_with("foo br  baz\n") &&
                   removing.controller().vim_state().unnamed_register.value().text == "a",
               "x after the click removes only the character under the caret");
    }
}

// VISUAL の次の 1 キーを待つ間のクリック（#2501・Vim 9.1 の測定）。待ちだけを捨て、VISUAL の種類と
// キャレットと選択はそのまま（次の `y` が同じ範囲を写す）。
void compare_awaited_click(std::string_view keys, std::string_view wait, std::int64_t row,
                           std::int64_t cell)
{
    Editing by_keys;
    prepare(by_keys.controller());
    vim_replay(by_keys.controller(), keys);
    const auto before = by_keys.controller().frame();
    vim_replay(by_keys.controller(), "y");
    Editing by_mouse;
    prepare(by_mouse.controller());
    vim_replay(by_mouse.controller(), keys);
    vim_replay(by_mouse.controller(), wait);
    press(by_mouse.controller(), row, cell);
    const auto clicked = by_mouse.controller().frame();
    vim_replay(by_mouse.controller(), "y");
    const std::string message =
        "a click while a key is awaited keeps VISUAL: " + std::string(keys) + " " +
        std::string(wait) + " row " + std::to_string(row) + " -> mode " +
        std::to_string(static_cast<int>(clicked.vim_mode)) + " caret " +
        std::to_string(clicked.caret.position.line.value) + ":" +
        std::to_string(clicked.caret.position.column.value) + " then y " +
        observed(by_mouse.controller());
    expect(clicked.vim_mode == before.vim_mode && clicked.caret.position == before.caret.position &&
               observed(by_mouse.controller()) == observed(by_keys.controller()),
           message.c_str());
}

// 待ちがあっても VISUAL を抜けるクリック。`[` `]` は Vim 9.1 の測定、`\` の族は Vim に無い Nib の
// 決め（#2501）。矩形の `i` `a` は Nib では待ちにならない今の形（ADR 0035 の決定 5・Vim は残る）。
// Esc と同じ選択を残す。
void compare_leaving_click(std::string_view keys, std::string_view wait)
{
    Editing by_keys;
    prepare(by_keys.controller());
    vim_replay(by_keys.controller(), keys);
    vim_replay(by_keys.controller(), "<Esc>gvy");
    Editing by_mouse;
    prepare(by_mouse.controller());
    vim_replay(by_mouse.controller(), keys);
    vim_replay(by_mouse.controller(), wait);
    press(by_mouse.controller(), 0, 5);
    const auto clicked = by_mouse.controller().frame();
    vim_replay(by_mouse.controller(), "gvy");
    const std::string message =
        "a click after " + std::string(keys) + std::string(wait) +
        " leaves VISUAL for the clicked character: " + observed(by_mouse.controller());
    expect(clicked.vim_mode == VimMode::normal &&
               clicked.caret.position == TextPosition{LineNumber{1}, Column{6}} &&
               observed(by_mouse.controller()) == observed(by_keys.controller()),
           message.c_str());
}

void verify_click_leaves_waiting()
{
    constexpr std::array<std::string_view, 5> waits{{"[", "]", "\\", "\\\\", "\\\\f"}};
    for (const std::string_view keys : {"lve", "lV", "l<C-v>3jl"})
    {
        for (const std::string_view wait : waits)
        {
            compare_leaving_click(keys, wait);
        }
    }
}

void verify_block_object_click()
{
    compare_leaving_click("l<C-v>3jl", "i");
    compare_leaving_click("l<C-v>3jl", "a");
}

// `g` の待ちのクリック（#2501・Vim 9.1 の測定）。same は押した字まで選ぶキーの列、mode は
// クリックの後のモード、caret はその位置。錨と同じ行なら伸ばした選択を `gv` に残して NORMAL。
struct PrefixClick
{
    std::string_view keys;
    std::int64_t row;
    std::int64_t cell;
    std::string_view same;
    VimMode mode;
    TextPosition caret;
};

constexpr std::array<PrefixClick, 13> prefix_clicks{{
    {"lve", 0, 5, "lv4l", VimMode::normal, {LineNumber{1}, Column{6}}},
    {"lve", 0, 0, "lvh", VimMode::normal, {LineNumber{1}, Column{1}}},
    {"lve", 0, 29, "lv$", VimMode::normal, {LineNumber{1}, Column{12}}},
    {"lvjj", 0, 5, "lv4l", VimMode::normal, {LineNumber{1}, Column{6}}},
    {"lV", 0, 5, "lV4l", VimMode::normal, {LineNumber{1}, Column{6}}},
    {"l<C-v>3jl", 0, 5, "l<C-v>4l", VimMode::normal, {LineNumber{1}, Column{6}}},
    {"l<C-v>3j$", 0, 5, "l<C-v>4l", VimMode::normal, {LineNumber{1}, Column{6}}},
    {"lve", 1, 0, "lvj", VimMode::visual, {LineNumber{2}, Column{1}}},
    {"lve", 4, 8, "lv4j7l", VimMode::visual, {LineNumber{5}, Column{9}}},
    {"4lvh", 4, 8, "4lv4j4l", VimMode::visual, {LineNumber{5}, Column{9}}},
    {"lV", 4, 8, "lV4j7l", VimMode::visual_line, {LineNumber{5}, Column{9}}},
    {"l<C-v>3jl", 4, 8, "l<C-v>4j7l", VimMode::visual_block, {LineNumber{5}, Column{9}}},
    {"l<C-v>3j$", 4, 8, "l<C-v>4j7l", VimMode::visual_block, {LineNumber{5}, Column{9}}},
}};

void compare_prefix_click(const PrefixClick &line, std::string_view wait)
{
    Editing by_keys;
    prepare(by_keys.controller());
    vim_replay(by_keys.controller(), line.same);
    vim_replay(by_keys.controller(), "<Esc>gvy");
    Editing by_mouse;
    prepare(by_mouse.controller());
    vim_replay(by_mouse.controller(), line.keys);
    vim_replay(by_mouse.controller(), wait);
    press(by_mouse.controller(), line.row, line.cell);
    const auto clicked = by_mouse.controller().frame();
    vim_replay(by_mouse.controller(), line.mode == VimMode::normal ? "gvy" : "y");
    const std::string message = "a click after g selects like Vim: " + std::string(line.keys) +
                                std::string(wait) + " row " + std::to_string(line.row) +
                                " -> mode " + std::to_string(static_cast<int>(clicked.vim_mode)) +
                                " caret " + std::to_string(clicked.caret.position.line.value) +
                                ":" + std::to_string(clicked.caret.position.column.value) + " " +
                                observed(by_mouse.controller()) + " vs " +
                                observed(by_keys.controller());
    expect(clicked.vim_mode == line.mode && clicked.caret.position == line.caret &&
               observed(by_mouse.controller()) == observed(by_keys.controller()),
           message.c_str());
}

void verify_click_after_g()
{
    for (const PrefixClick &line : prefix_clicks)
    {
        for (const std::string_view wait : {"g", "3g", "\"ag"})
        {
            compare_prefix_click(line, wait);
        }
    }
}

// 待ちに食べられた押しからのドラッグは何も伸ばさず、次の押しからのドラッグはふつうに選ぶ（#2501）。
void compare_eaten_drag(std::string_view keys, std::int64_t row, std::int64_t cell)
{
    Editing still;
    prepare(still.controller());
    vim_replay(still.controller(), keys);
    press(still.controller(), row, cell);
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, keys);
    press(controller, row, cell);
    drag(controller, 0, 8);
    drag(controller, 4, 3);
    const auto dragged = controller.frame();
    const auto kept = still.controller().frame();
    vim_replay(still.controller(), "<Esc>gvy");
    vim_replay(controller, "<Esc>gvy");
    const std::string message =
        "a drag from a press the wait took selects nothing: " + std::string(keys) + " " +
        observed(controller) + " vs " + observed(still.controller());
    expect(dragged.vim_mode == kept.vim_mode && dragged.caret.position == kept.caret.position &&
               observed(controller) == observed(still.controller()),
           message.c_str());
    static_cast<void>(controller.apply(VisibleLines{8, TextViewGeometry{400, 20, 96}}));
    press(controller, 0, 4);
    drag(controller, 0, 6);
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "bar",
           "the next press drags a selection as usual");
}

void verify_eaten_drag()
{
    for (const std::string_view keys : {"lvef", "lVf", "l<C-v>3jlf", "lveg", "lVg", "l<C-v>3jlg"})
    {
        compare_eaten_drag(keys, 0, 5);
        compare_eaten_drag(keys, 4, 8);
    }
}

// 待ちに食べられた押しの後の `d` と `.`、矩形の `$` は、押しが無かったときと同じ（#2501）。
void verify_eaten_click_then_keys()
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 4> edits{
        {{"lve", "d"}, {"lve", "dj0."}, {"lV", "d."}, {"l<C-v>3j$", "d"}}};
    for (const auto &[keys, after] : edits)
    {
        Editing by_keys;
        prepare(by_keys.controller());
        vim_replay(by_keys.controller(), keys);
        vim_replay(by_keys.controller(), after);
        Editing by_mouse;
        prepare(by_mouse.controller());
        vim_replay(by_mouse.controller(), keys);
        vim_replay(by_mouse.controller(), "f");
        press(by_mouse.controller(), 0, 5);
        vim_replay(by_mouse.controller(), after);
        const std::string message =
            "keys after a press the wait took act as without it: " + std::string(keys) +
            std::string(after) + " " + observed(by_mouse.controller()) + " vs " +
            observed(by_keys.controller());
        expect(observed(by_mouse.controller()) == observed(by_keys.controller()), message.c_str());
    }
}

// 矩形の `i` `a` は Nib では待たない（ADR 0035 の決定 5・Vim は待つ）ので、行の 2
// つの種類だけ見る。
void verify_click_while_waiting()
{
    constexpr std::array<std::string_view, 18> waits{{"f", "F", "t", "T", "r", "\"", "m", "'", "`",
                                                      "@", "q", "z", "Z", "<C-w>", "gr", "3f",
                                                      "\"af", "\"ar"}};
    for (const std::string_view wait : waits)
    {
        for (const std::string_view keys : {"lve", "lV", "l<C-v>3jl"})
        {
            compare_awaited_click(keys, wait, 0, 5);
            compare_awaited_click(keys, wait, 4, 8);
        }
    }
    for (const std::string_view wait : {"i", "a", "3i"})
    {
        for (const std::string_view keys : {"lve", "lV"})
        {
            compare_awaited_click(keys, wait, 0, 5);
            compare_awaited_click(keys, wait, 4, 8);
        }
    }
}

// INSERT のドラッグと `Ctrl-o` の VISUAL の中のクリックは INSERT へ戻ってそこへ動く（Vim 9.1 の
// 測定）。
void verify_click_in_insert_visual()
{
    for (const std::string_view entered : {std::string_view{"i"}, std::string_view{"A<C-o>vh"}})
    {
        Editing editing;
        auto &controller = editing.controller();
        prepare(controller);
        vim_replay(controller, entered);
        if (entered == "i")
        {
            press(controller, 0, 1);
            drag(controller, 0, 5);
        }
        const bool visual = controller.frame().vim_mode == VimMode::visual;
        press(controller, 0, 8);
        vim_replay(controller, "Q");
        expect(visual && controller.frame().vim_mode == VimMode::insert &&
                   whole_vim_body(controller).starts_with("foo bar Q baz\n"),
               "a click in an INSERT VISUAL goes back to INSERT at the click like Vim");
    }
}

// 押しの手ぶれ（同じ字の上の 0〜2 画素）は VISUAL に入らず、キャレットは今のクリックと同じ
// （#2188 のレビュー 1・ui は SM_CXDRAG を越えるまで送らないが、送られても同じ字なら動かない）。
void verify_press_jitter()
{
    // 1 行目の o（升 1）の左 1/4・中央・右 3/4 と、3 行目の「日」の右半分（升 1 の中央）。
    constexpr std::array<std::pair<float, std::int64_t>, 4> presses{
        {{12.5F, 0}, {15.0F, 0}, {17.5F, 0}, {15.0F, 2}}};
    for (const auto &[x, row] : presses)
    {
        Editing clicking;
        prepare(clicking.controller());
        static_cast<void>(clicking.controller().apply(
            PointText{x, row, SelectionAnchoring::collapse, PointerClicks::single}));
        const auto clicked = clicking.controller().frame().caret.position;
        for (const float moved : {0.0F, 1.0F, 2.0F})
        {
            Editing editing;
            auto &controller = editing.controller();
            prepare(controller);
            static_cast<void>(controller.apply(
                PointText{x, row, SelectionAnchoring::collapse, PointerClicks::single}));
            static_cast<void>(controller.apply(
                PointText{x + moved, row, SelectionAnchoring::extend, PointerClicks::single,
                          PointerShape::characters, PointerReach::extends}));
            expect(controller.frame().vim_mode == VimMode::normal &&
                       controller.frame().caret.position == clicked,
                   "a press that shakes on its character stays a click");
        }
    }
    // 右半分を押して右へ引くと、押した字から選ぶ（Vim と同じ）。
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    static_cast<void>(
        controller.apply(PointText{17.5F, 0, SelectionAnchoring::collapse, PointerClicks::single}));
    drag(controller, 0, 4);
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "oo b",
           "a drag from the right half of a character starts at that character");
}

// Shift+ダブルクリックは今までどおり語を選ぶ（#2188 のレビュー 3）。覚えた語の起点は本文が
// 変わったら使わない。
void verify_shift_double_and_stale_word()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    static_cast<void>(controller.apply(
        PointText{at_cell(5), 0, SelectionAnchoring::extend, PointerClicks::double_}));
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "bar",
           "Shift+double click selects the word");
    press(controller, 0, 5);
    press(controller, 0, 5, PointerClicks::double_);
    vim_replay(controller, "<Esc>0x");
    static_cast<void>(
        controller.apply(dragged_to(0, 9, PointerClicks::double_, PointerShape::characters)));
    vim_replay(controller, "y");
    expect(controller.vim_state().unnamed_register.value().text == "oo bar  ba",
           "a drag after the text changed does not grow from the old word");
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
    // whole_vim_body は画面の行数を本文の全部に置き直すので、押しの前に寸法を戻す。
    static_cast<void>(controller.apply(VisibleLines{8, TextViewGeometry{400, 20, 96}}));
    vim_replay(controller, "<Esc>qa");
    press(controller, 0, 1);
    drag(controller, 0, 5);
    vim_replay(controller, "yq");
    const auto index = vim_register_index(U'a').value_or(0);
    const std::string recorded = controller.vim_state().registers.registers.at(index).value().text;
    expect(recorded == "y",
           ("a drag while recording a macro is not recorded: " + recorded).c_str());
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

// Ctrl+Z / Ctrl+Shift+Z は本文に字を打たない（#2188 のレビュー 2）。INSERT のドラッグ・`Ctrl-o` の
// VISUAL と回数・矩形の INSERT・オペレータ・レジスタの待ち・回数・REPLACE・補完の面・録画中・
// IME の変換中。戻してやり直すと元の本文に戻る。
void verify_history_never_types()
{
    constexpr std::array<std::string_view, 10> waits{
        {"i", "i<C-o>v", "i<C-o>2", "<C-v>jI", "d", "\"", "3", "R", "A <C-n>", "qai"}};
    for (const std::string_view keys : waits)
    {
        Editing editing;
        auto &controller = editing.controller();
        prepare(controller);
        vim_replay(controller, keys);
        if (keys == "i")
        {
            press(controller, 0, 1);
            drag(controller, 0, 5);
        }
        const std::string before = whole_vim_body(controller);
        static_cast<void>(controller.apply(HistoryAction{HistoryDirection::undo}));
        const std::string undone = whole_vim_body(controller);
        static_cast<void>(controller.apply(HistoryAction{HistoryDirection::redo}));
        const std::string message = "Ctrl+Z and Ctrl+Shift+Z type nothing after " +
                                    std::string(keys) + ": " + undone + " / " +
                                    whole_vim_body(controller);
        expect(undone.find('u') == std::string::npos && whole_vim_body(controller) == before,
               message.c_str());
    }
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    vim_replay(controller, "i");
    static_cast<void>(controller.apply(ComposeText{composed_of("に", {}, 0)}));
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::undo}));
    expect(whole_vim_body(controller) == sample, "Ctrl+Z while the IME composes does nothing");
}

// 保存の後の 1 編集を Ctrl+Z で戻すと未保存の印が消える。
void verify_history_saved_mark()
{
    Editing editing;
    auto &controller = editing.controller();
    prepare(controller);
    static_cast<void>(controller.apply(SaveDocument{sample_path(), TextEncoding::utf8}));
    vim_replay(controller, "x");
    const bool marked = controller.frame().document.save_state == SaveState::modified;
    static_cast<void>(controller.apply(HistoryAction{HistoryDirection::undo}));
    expect(marked && controller.frame().document.save_state == SaveState::saved,
           "Ctrl+Z back to the saved text clears the unsaved mark");
}
} // namespace

void verify_vim_mouse_scope()
{
    verify_same_as_keys();
    verify_past_end_append();
    verify_still_press();
    verify_shift_click();
    verify_click_in_visual();
    verify_click_ends_every_visual();
    verify_click_while_waiting();
    verify_click_leaves_waiting();
    verify_click_after_g();
    verify_block_object_click();
    verify_eaten_drag();
    verify_eaten_click_then_keys();
    verify_click_in_insert_visual();
    verify_press_jitter();
    verify_shift_double_and_stale_word();
    verify_word_drag();
    verify_insert_drag();
    verify_insert_drag_escape();
    verify_drag_drops_waits();
    verify_ordinary_ignores_block();
    verify_history_keys();
    verify_history_never_types();
    verify_history_saved_mark();
}
} // namespace nenenib::tests
