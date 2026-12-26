// scope `--zen` の単体テスト（ADR 0208）。Zen の配置の純関数（zen_body・zen_pane_layouts・
// zen_title_bar・zen_status_bar）を幅 × 拡大率 × 面で縛り、application の出入り（隠す物の値を
// 変えない・frame の木とミニマップともう 1
// つの枠が値なし・先頭の行とキャレットが跳ばない・保存しない） と、待ちの無い Esc を 2
// 回で出る数え（決定 7）の契約。
#include "BodyLayout.hpp"
#include "CancelSelection.hpp"
#include "CharacterCount.hpp"
#include "CommandLayout.hpp"
#include "DevicePixels.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorDelivery.hpp"
#include "EditorFrame.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "EndSession.hpp"
#include "FontSize.hpp"
#include "InsertText.hpp"
#include "KeyPress.hpp"
#include "LayoutRect.hpp"
#include "Minimap.hpp"
#include "PaneLayouts.hpp"
#include "PaneSide.hpp"
#include "PaneSplit.hpp"
#include "Scopes.hpp"
#include "ScrollLines.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SessionEnd.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "StatusBarHit.hpp"
#include "StatusBarLayout.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarLayout.hpp"
#include "ToggleExplorer.hpp"
#include "ToggleZen.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"
#include "ZenLayout.hpp"
#include "ZenMode.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr float advance = 9.0F;

[[nodiscard]] core::LayoutRect client_of(std::int32_t width, std::int32_t height) noexcept
{
    return core::LayoutRect{0, 0, width, height};
}

// 広い窓: 80 桁 × 字幅（切り上げ）＋ キャレットの幅で、左右の余白が同じ（奇数の 1 画素は右）。
// 縦・行の高さ・見えている行数は普通の 1 枠と同じ。行番号の欄は幅 0。
void verify_zen_body_wide()
{
    for (const auto dpi : {96U, 144U})
    {
        const auto font = core::default_font_size();
        const auto client = client_of(1601, 900);
        const auto zen = core::zen_body(client, dpi, font, advance);
        const auto plain = core::body_layout(1601, 900, dpi, font);
        const auto text = core::width_of(zen.content);
        expect(text == 720 + plain.caret_width && core::width_of(zen.band) == text,
               "the zen body is eighty columns and the caret wide");
        const auto left = zen.band.left;
        const auto right = 1601 - zen.band.right;
        expect(right - left == 0 || right - left == 1,
               "the zen body leaves the same margin on both sides");
        expect(core::width_of(zen.gutter) == 0 && zen.gutter.left == zen.content.left,
               "the zen body has no gutter");
        expect(zen.line_height == plain.line_height && zen.caret_width == plain.caret_width,
               "the zen body keeps the line height of the one-pane body");
        // 上の空きは窓の高さの 12%（900 は 108 画素で 48〜160 DIP の間）、下は帯の 16 DIP 上。
        const auto line_top = 900 - core::to_pixels(38, dpi);
        expect(zen.band.top == 108 && zen.content.top == 108 &&
                   zen.band.bottom == line_top - core::to_pixels(16, dpi) &&
                   zen.visible_lines ==
                       static_cast<std::size_t>((zen.band.bottom - 108) / zen.line_height),
               "the zen body starts 12 percent down and stops 16 DIP above the line");
    }
}

// 上の空きは 48〜160 DIP に収め、本文が 5 行入らない低い窓では帯の下まで詰める。
void verify_zen_body_heights()
{
    const auto font = core::default_font_size();
    for (const auto dpi : {96U, 144U})
    {
        const auto tall = core::zen_body(client_of(1600, 3000), dpi, font, advance);
        const auto short_one = core::zen_body(client_of(1600, 420), dpi, font, advance);
        expect(tall.band.top == core::to_pixels(160, dpi) &&
                   short_one.band.top == std::max(core::to_pixels(48, dpi), 50),
               "the space above the zen body stays between 48 and 160 DIP");
        const auto low = core::zen_body(client_of(1600, 150), dpi, font, advance);
        const auto floor = core::body_band(1600, 150, dpi).top;
        const auto room = low.band.bottom - (5 * low.line_height);
        expect(low.band.top == std::max(room, floor) && low.band.top < core::to_pixels(48, dpi),
               "a low window closes the space above so that five rows fit");
    }
}

// 狭い窓: 窓の幅 − 左右の余白（24 DIP ずつ）。余白より狭い窓は幅 0。
void verify_zen_body_narrow()
{
    for (const auto dpi : {96U, 144U})
    {
        const auto font = core::default_font_size();
        const auto margin = core::to_pixels(core::zen_side_margin_dips, dpi);
        const auto zen = core::zen_body(client_of(400, 600), dpi, font, advance);
        expect(zen.band.left == margin && zen.band.right == 400 - margin &&
                   zen.content ==
                       core::LayoutRect{margin, zen.content.top, 400 - margin, zen.content.bottom},
               "a narrow window gives the zen body all but the two margins");
        const auto tiny = core::zen_body(client_of(2 * margin - 1, 600), dpi, font, advance);
        expect(core::width_of(tiny.content) == 0 && core::width_of(tiny.band) == 0,
               "a window narrower than the margins leaves no width");
    }
}

// 測れない字幅は 0.6 em の見積もり。全画面（モニターの全部の client）も同じ関数で中央に置く。
void verify_zen_body_estimate_and_fullscreen()
{
    const auto font = core::default_font_size();
    const auto estimated = core::zen_body(client_of(3000, 900), 96, font, 0.0F);
    const float raw = core::font_size_dips(font) * 0.6F * 80.0F;
    auto whole = static_cast<std::int32_t>(raw);
    whole = static_cast<float>(whole) < raw ? whole + 1 : whole;
    expect(core::width_of(estimated.content) == whole + estimated.caret_width,
           "an unmeasured column is estimated at 0.6 em");
    const auto monitor = core::zen_body(client_of(2560, 1440), 144, font, 13.5F);
    expect(core::width_of(monitor.content) == 1080 + monitor.caret_width &&
               (2560 - monitor.band.right) - monitor.band.left <= 1,
           "a full screen client centres the same eighty columns");
}

// 2 枠でも 1 枠。どちらの側を操作していても同じ枠を返す。
void verify_zen_pane_layouts()
{
    const auto panes =
        core::zen_pane_layouts(client_of(1600, 900), 96, core::default_font_size(), advance);
    expect(!panes.second.has_value() && !panes.divider.has_value() &&
               core::active_pane_layout(panes, core::PaneSide::second).band == panes.first.band &&
               !core::other_pane_layout(panes, core::PaneSide::first).has_value(),
           "the zen layout shows only one pane whichever side is active");
    expect(!core::split_divider_hit(panes, 96, panes.first.band.right, 300),
           "the zen layout has no divider to grab");
}

// 帯: 矩形だけを残す。帯の中はどこも caption（窓を掴める）、帯の外は none。
void verify_zen_title_bar()
{
    for (const auto dpi : {96U, 144U})
    {
        const core::TitleBarInput input{1200, dpi, 3, 0, 0, std::nullopt};
        const auto title = core::zen_title_bar(core::title_bar_layout(input));
        const auto band = title.band;
        bool caption = true;
        for (std::int32_t x = band.left; x < band.right; x += 7)
        {
            caption =
                caption &&
                core::title_bar_target(title, x, band.top + 1).hit == core::TitleBarHit::caption &&
                core::title_bar_target(title, x, band.bottom - 1).hit == core::TitleBarHit::caption;
        }
        expect(caption && title.tab_count == 0 && core::width_of(title.close) == 0 &&
                   core::width_of(title.viewport) == 0,
               "the zen band is all caption with no tab nor window button");
        expect(core::title_bar_target(title, 10, band.bottom + 1).hit == core::TitleBarHit::none,
               "below the zen band nothing is hit");
    }
}

// 下の 1 行: 本文と同じ左右・ステータスバーと同じ上下。どこも押せず、入力行は 1 行の左右。補完の
// 面の行数はステータスバーのときと同じ。
void verify_zen_status_bar()
{
    for (const auto dpi : {96U, 144U})
    {
        const auto status = core::status_bar_layout(1600, 900, dpi);
        const auto body =
            core::zen_body(client_of(1600, 900), dpi, core::default_font_size(), advance);
        const auto line = core::zen_status_bar(status, body, dpi);
        expect(line.band == core::LayoutRect{body.band.left, 900 - core::to_pixels(38, dpi),
                                             body.band.right, 900 - core::to_pixels(10, dpi)},
               "the zen line is 28 DIP high, spans the zen body and floats 10 DIP up");
        bool none = true;
        for (std::int32_t x = 0; x < 1600; x += 5)
        {
            none = none &&
                   core::status_bar_hit(line, x, line.band.top + 2) == core::StatusBarHit::none;
        }
        expect(none, "nothing on the zen line can be pressed");
        const auto command = core::command_layout(line, dpi, 4);
        expect(command.input == line.band && command.visible_rows == 4 &&
                   command.panel.bottom == line.band.top,
               "the input line fills the zen line and the completions sit on it");
    }
}

[[nodiscard]] core::EditorSettings minimap_settings()
{
    return core::minimap_set(core::default_editor_settings(), true);
}

void type_lines(app::EditorController &controller)
{
    applied(controller, app::VisibleLines{3, core::TextViewGeometry{900, 20, 96}, 1200, 800});
    applied(controller, app::InsertText{"l1\nl2\nl3\nl4\nl5\nl6\nl7\nl8"});
}

// 出入りで木・ミニマップ・割りの値を変えない。Zen の間の frame は面ももう 1 つの枠も値なし。
void verify_zen_hides_without_changing()
{
    Editing editing{SettingsReading{std::optional{minimap_settings()}}};
    auto &controller = editing.controller();
    type_lines(controller);
    applied(controller, app::ToggleExplorer{});
    applied(controller, app::SplitPane{core::SplitLayout::vertical});
    const auto before = controller.frame();
    expect(before.explorer.has_value() && before.minimap.has_value() && before.other.has_value() &&
               controller.explorer_focused() && before.zen == core::ZenMode::off,
           "the window starts with the tree, the minimap and two panes");
    const auto zen = controller.apply_frame(app::ToggleZen{});
    expect(zen.zen == core::ZenMode::on && controller.zen() == core::ZenMode::on &&
               !zen.explorer.has_value() && !zen.minimap.has_value() && !zen.other.has_value() &&
               zen.layout == core::SplitLayout::none,
           "zen hides the tree, the minimap and the other pane");
    expect(!controller.explorer_width().has_value() && !controller.minimap_shown() &&
               !controller.explorer_focused() && zen.settings.explorer &&
               controller.pane_split().layout == core::SplitLayout::vertical,
           "zen keeps the tree setting and the split and moves the focus to the text");
    const auto back = controller.apply_frame(app::ToggleZen{});
    expect(back.zen == core::ZenMode::off && back.explorer.has_value() &&
               back.minimap.has_value() && back.other.has_value() &&
               back.layout == core::SplitLayout::vertical && !controller.explorer_focused(),
           "leaving zen shows them all again");
    Editing fresh;
    expect(fresh.controller().zen() == core::ZenMode::off &&
               fresh.controller().frame().zen == core::ZenMode::off,
           "a new window never starts in zen");
}

// 出入りで見えている先頭の行とキャレットが跳ばない（窓が幅を送り直しても同じ）。
void verify_zen_keeps_view()
{
    Editing editing;
    auto &controller = editing.controller();
    type_lines(controller);
    const auto before = controller.frame();
    applied(controller, app::ToggleZen{});
    const auto inside = controller.apply_frame(
        app::VisibleLines{3, core::TextViewGeometry{729, 20, 96}, 1200, 800});
    expect(inside.first_visible == before.first_visible &&
               inside.caret.position == before.caret.position,
           "entering zen keeps the first line and the caret");
    applied(controller, app::ToggleZen{});
    const auto after = controller.apply_frame(
        app::VisibleLines{3, core::TextViewGeometry{900, 20, 96}, 1200, 800});
    expect(after.first_visible == before.first_visible &&
               after.caret.position == before.caret.position,
           "leaving zen keeps the first line and the caret");
}

[[nodiscard]] bool asks_leave(const app::EditorDelivery &delivery)
{
    return delivery.operation_request == core::EditorOperation::toggle_zen;
}

[[nodiscard]] app::VimKeyPress vim(core::VimSpecialKey key)
{
    return app::VimKeyPress{core::VimKey{key}};
}

[[nodiscard]] app::VimKeyPress vim(char32_t code)
{
    return app::VimKeyPress{core::VimKey{core::VimCharacter{code}}};
}

// 通常モード: 閉じる物の無い Esc を 2 回で出る。合図は数を保ち、ほかの操作は数え直す。
void verify_ordinary_escapes()
{
    Editing editing;
    auto &controller = editing.controller();
    type_lines(controller);
    expect(!asks_leave(controller.apply(app::CancelSelection{})) &&
               !asks_leave(controller.apply(app::CancelSelection{})),
           "Esc twice outside zen asks nothing");
    applied(controller, app::ToggleZen{});
    expect(!asks_leave(controller.apply(app::CancelSelection{})) &&
               asks_leave(controller.apply(app::CancelSelection{})),
           "Esc twice in zen asks to leave");
    expect(!asks_leave(controller.apply(app::CancelSelection{})),
           "the count starts again after leaving is asked");
    applied(controller, app::WorkCompleted{});
    expect(asks_leave(controller.apply(app::CancelSelection{})),
           "a signal between the two Esc keeps the count");
    applied(controller, app::CancelSelection{});
    applied(controller, app::ScrollLines{0});
    expect(!asks_leave(controller.apply(app::CancelSelection{})),
           "another operation between the two Esc starts the count again");
    applied(controller, app::ToggleZen{});
    applied(controller, app::ToggleZen{});
    applied(controller, app::InsertText{"x"});
    applied(controller, app::ScrollLines{0});
    applied(controller, app::SelectAll{});
    expect(!asks_leave(controller.apply(app::CancelSelection{})) &&
               !asks_leave(controller.apply(app::CancelSelection{})) &&
               asks_leave(controller.apply(app::CancelSelection{})),
           "an Esc that drops the selection is not counted");
}

// Vim: NORMAL の待ちの無い Esc を 2 回。INSERT を抜ける Esc と回数を捨てる Esc は数えない。
void verify_vim_escapes()
{
    Editing editing;
    auto &controller = editing.controller();
    type_lines(controller);
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    applied(controller, app::ToggleZen{});
    expect(!asks_leave(controller.apply(vim(core::VimSpecialKey::escape))) &&
               asks_leave(controller.apply(vim(core::VimSpecialKey::escape))),
           "two resting Esc keys in normal mode ask to leave");
    applied(controller, vim(U'i'));
    expect(!asks_leave(controller.apply(vim(core::VimSpecialKey::escape))) &&
               !asks_leave(controller.apply(vim(core::VimSpecialKey::escape))) &&
               asks_leave(controller.apply(vim(core::VimSpecialKey::escape))),
           "the Esc that leaves insert mode is not counted");
    applied(controller, vim(U'3'));
    expect(!asks_leave(controller.apply(vim(core::VimSpecialKey::escape))) &&
               !asks_leave(controller.apply(vim(core::VimSpecialKey::escape))) &&
               asks_leave(controller.apply(vim(core::VimSpecialKey::escape))),
           "the Esc that drops a count is not counted");
    applied(controller, vim(core::VimSpecialKey::escape));
    applied(controller, vim(U'j'));
    expect(!asks_leave(controller.apply(vim(core::VimSpecialKey::escape))),
           "a key between the two Esc starts the count again");
    expect(controller.frame().vim_mode == core::VimMode::normal,
           "the counted Esc keeps its vim meaning");
}

// 折り返す文書でも、出入りで見えている先頭の行とキャレットが跳ばない（幅が変わって画面行の数が
// 変わっても同じ）。
void verify_zen_keeps_wrapped_view()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{5, core::TextViewGeometry{100, 20, 96}, 1200, 800});
    std::string text;
    for (char letter = 'a'; letter < 'm'; ++letter)
    {
        text.append(25, letter);
        text.push_back('\n');
    }
    applied(controller, app::InsertText{text});
    const auto before = controller.frame();
    expect(before.lines.front().screen_rows == 3, "the lines wrap in the plain window");
    applied(controller, app::ToggleZen{});
    const auto inside = controller.apply_frame(
        app::VisibleLines{5, core::TextViewGeometry{200, 20, 96}, 1200, 800});
    expect(inside.first_visible == before.first_visible &&
               inside.caret.position == before.caret.position,
           "entering zen keeps the first wrapped line and the caret");
    applied(controller, app::ToggleZen{});
    const auto after = controller.apply_frame(
        app::VisibleLines{5, core::TextViewGeometry{100, 20, 96}, 1200, 800});
    expect(after.first_visible == before.first_visible &&
               after.caret.position == before.caret.position,
           "leaving zen keeps the first wrapped line and the caret");
}

[[nodiscard]] core::EditorSettings tree_settings()
{
    auto settings = core::default_editor_settings();
    settings.explorer = true;
    settings.explorer_width = 400;
    return settings;
}

// 木を開いたまま Zen で窓を閉じても、Zen でなく閉じたときと同じ物を書く（設定は書かない）。
// 起こし直すと木と幅が戻り、Zen ではない（割りはどちらの道でも窓の中だけの値）。
void verify_zen_restart_restores()
{
    Editing plain{SettingsReading{tree_settings()}};
    Editing zen{SettingsReading{tree_settings()}};
    for (Editing *editing : {&plain, &zen})
    {
        applied(editing->controller(), app::VisibleLines{10});
        applied(editing->controller(), app::SplitPane{core::SplitLayout::vertical});
    }
    applied(zen.controller(), app::ToggleZen{});
    applied(zen.controller(), app::ToggleExplorer{});
    for (Editing *editing : {&plain, &zen})
    {
        applied(editing->controller(), app::EndSession{app::SessionEnd::window_closed});
    }
    const auto listed = [](Editing &editing)
    {
        const auto &written = editing.session().written();
        return written.has_value() ? written.value().tabs.size() : std::size_t{99};
    };
    expect(zen.settings().writes() == 0 && plain.settings().writes() == 0 &&
               zen.session().writes() == plain.session().writes() && listed(zen) == listed(plain),
           "closing in zen writes the same as closing outside it and no settings");
    Editing again{SettingsReading{tree_settings()}};
    applied(again.controller(), app::VisibleLines{10});
    const auto frame = again.controller().frame();
    const auto width = again.controller().explorer_width();
    expect(frame.zen == core::ZenMode::off && frame.explorer.has_value() && width.has_value() &&
               width.value().dips == std::optional<std::int32_t>{400},
           "the next window starts outside zen with the tree at its width");
}

// Zen の間は隠れた木へ焦点を移す鍵（Ctrl+Shift+E）が何も変えない（焦点も設定も・決定 3）。
void verify_zen_tree_key_does_nothing()
{
    Editing editing{SettingsReading{tree_settings()}};
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::ToggleZen{});
    applied(controller, app::ToggleExplorer{});
    applied(controller, app::ToggleExplorer{});
    expect(editing.settings().writes() == 0 && !controller.explorer_focused() &&
               controller.frame().settings.explorer,
           "the tree key in zen neither moves the focus nor writes the settings");
    const auto back = controller.apply_frame(app::ToggleZen{});
    expect(back.explorer.has_value() && !controller.explorer_focused(),
           "leaving zen shows the tree without the focus");
    Editing closed;
    applied(closed.controller(), app::ToggleZen{});
    applied(closed.controller(), app::ToggleExplorer{});
    expect(closed.settings().writes() == 0 && !closed.controller().frame().settings.explorer,
           "the tree key in zen does not open a closed tree");
}

// 押し続けの自動の連打の Esc は 2 回目に数えず、数え直しもしない（決定 7）。
void verify_repeated_escapes()
{
    Editing editing;
    auto &controller = editing.controller();
    type_lines(controller);
    applied(controller, app::ToggleZen{});
    expect(!asks_leave(controller.apply(app::CancelSelection{})), "the first Esc is counted");
    bool held = false;
    for (int repeat = 0; repeat < 3; ++repeat)
    {
        controller.hold_key(app::KeyPress::repeated_escape, 0);
        held = held || asks_leave(controller.apply(app::CancelSelection{}));
    }
    expect(!held, "Esc repeated by holding the key is not the second Esc");
    controller.hold_key(app::KeyPress::first, 0);
    expect(asks_leave(controller.apply(app::CancelSelection{})),
           "a new press after holding is the second Esc");
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    applied(controller, app::ToggleZen{});
    applied(controller, vim(core::VimSpecialKey::escape));
    controller.hold_key(app::KeyPress::repeated_escape, 0);
    expect(!asks_leave(controller.apply(vim(core::VimSpecialKey::escape))),
           "a held Esc in vim is not the second Esc either");
}

// 1 バイトずつ数えた字数（8 バイトずつの数えと比べる元）。
[[nodiscard]] std::size_t plain_count(std::string_view view)
{
    std::size_t plain = 0;
    for (const char byte : view)
    {
        const auto unit = static_cast<unsigned char>(byte);
        plain += ((unit & 0xC0U) != 0x80U && unit != '\n' && unit != '\r') ? 1U : 0U;
    }
    return plain;
}

// 8 バイトずつの数えと 1 バイトずつの数えが、どのバイトとどの位置の始まりでも同じ。
void verify_word_count()
{
    std::string every;
    for (int value = 0; value < 3 * 256; ++value)
    {
        every.push_back(static_cast<char>(value % 256));
    }
    bool same = true;
    for (std::size_t start = 0; start < 16; ++start)
    {
        const std::string_view view = std::string_view(every).substr(start);
        same = same && core::character_count(view) == plain_count(view);
    }
    expect(same, "the word-at-a-time count matches the byte-at-a-time count");
}

// 字数は改行を除くコードポイント。Zen の間だけ数え、1 MiB を超える本文では出さない（決定 7）。
void verify_zen_characters()
{
    expect(core::character_count("a\r\n\xC3\xA9\xE6\x97\xA5\n") == 3 &&
               core::character_count("") == 0,
           "characters are code points without line breaks");
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{3});
    applied(controller, app::InsertText{"ab\n\xE6\x97\xA5\xE6\x9C\xAC\nx"});
    expect(!controller.frame().zen_characters.has_value(), "outside zen nothing is counted");
    applied(controller, app::ToggleZen{});
    expect(controller.frame().zen_characters == std::optional<std::size_t>{5},
           "zen counts the characters of the document");
    applied(controller, app::InsertText{"\xC3\xA9"});
    expect(controller.frame().zen_characters == std::optional<std::size_t>{6},
           "an edit counts again");
    applied(controller, app::InsertText{std::string(core::character_count_limit_bytes, 'a')});
    expect(!controller.frame().zen_characters.has_value(), "a document over 1 MiB shows no count");
}
} // namespace

void verify_zen_scope()
{
    verify_zen_body_wide();
    verify_zen_body_heights();
    verify_zen_body_narrow();
    verify_zen_body_estimate_and_fullscreen();
    verify_zen_pane_layouts();
    verify_zen_title_bar();
    verify_zen_status_bar();
    verify_zen_hides_without_changing();
    verify_zen_keeps_view();
    verify_ordinary_escapes();
    verify_vim_escapes();
    verify_zen_keeps_wrapped_view();
    verify_zen_restart_restores();
    verify_zen_tree_key_does_nothing();
    verify_repeated_escapes();
    verify_word_count();
    verify_zen_characters();
}
} // namespace nenenib::tests
