// #1836（施主決定 D102・ADR 0170 の決定 5）: 設定の面（右の引き出し）の画素と鍵の振り分け。WIC の
// bitmap（SoftwareTarget）に SettingsPanelPainter で描き、面の地が panel・左の境が panel_border の
// 1 DIP・面の外には何も描かない（暗幕なし）・焦点の行に current_line の面と text
// の枠（#1929）・スイッチのオンは accent で つまみが右・オフは toggle でつまみが左・段の印は high
// だけが heavy の色・細い窓（700 DIP 未満）は 全幅で `:set`
// の名前を描かない・文字組みの保持が描き直しで増えないことを、ダークとライトで
// 確かめる。配置は製品と同じ core::settings_layout。bitmap は 80 画素の高さなので、帯を平行移動して
// 見たい行を bitmap に入れる。窓・device は作らない。字の画素は字体に依るので、Segoe UI と Consolas
// が無い機械では測らない（QLT-013）。鍵の表（settings_key_action）は窓を作らずに確かめる。
#include "Appearance.hpp"
#include "BuiltinTheme.hpp"
#include "BuiltinThemes.hpp"
#include "CostTier.hpp"
#include "DevicePixels.hpp"
#include "DirectWriteFactory.hpp"
#include "DisplayLanguage.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "LanguageServerRowAction.hpp"
#include "LanguageServerRowState.hpp"
#include "LayoutRect.hpp"
#include "OperationBindings.hpp"
#include "OperationShortcut.hpp"
#include "Palette.hpp"
#include "PaletteRowLayouts.hpp"
#include "RgbColor.hpp"
#include "SettingsChoiceLayout.hpp"
#include "SettingsChoiceView.hpp"
#include "SettingsChoices.hpp"
#include "SettingsItemKind.hpp"
#include "SettingsKeyAction.hpp"
#include "SettingsKeys.hpp"
#include "SettingsLayout.hpp"
#include "SettingsLayoutItem.hpp"
#include "SettingsLayoutRequest.hpp"
#include "SettingsPanel.hpp"
#include "SettingsPanelFormats.hpp"
#include "SettingsPanelPainter.hpp"
#include "SettingsPanelText.hpp"
#include "SettingsPlacement.hpp"
#include "SettingsRow.hpp"
#include "SettingsRowView.hpp"
#include "SettingsRows.hpp"
#include "SettingsScrollSettled.hpp"
#include "SettingsSection.hpp"
#include "SettingsSectionTab.hpp"
#include "SettingsSubject.hpp"
#include "SettingsTextWidths.hpp"
#include "SettingsValue.hpp"
#include "SettingsView.hpp"
#include "SoftwareTarget.hpp"
#include "UiTexts.hpp"
#include "Utf16.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <dwrite.h>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <wrl/client.h>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using nenenib::ui::win32::PaletteRowLayouts;
using nenenib::ui::win32::SettingsKeyAction;
using nenenib::ui::win32::SettingsPanelFormats;
using nenenib::ui::win32::SettingsPanelPainter;
using nenenib::ui::win32::SettingsPanelText;
using nenenib::ui::win32::SettingsPlacement;
using Pixels = SoftwareTarget::Pixels;

constexpr std::uint32_t dpi = 96;
constexpr std::size_t channels = 4;
constexpr std::int32_t strip_height = 80;
// 帯の高さ（行が全部入る）と、見たい行の上端を置く bitmap の y。
constexpr std::int32_t band_height = 2000;
constexpr std::int32_t shown_top = 10;
constexpr std::int32_t wide_width = 1280;
constexpr std::int32_t narrow_width = 520;
constexpr core::RgbColor heavy{255, 107, 107};
constexpr core::RgbColor black{0, 0, 0};
// 見本の行: 配色（選ぶ欄）・折り返し（オン）・操作の案内（オフ）・字の大きさ（段の上下）・括弧の
// 相手（常にオン・low）・言語サーバー（オン・high・裏）。
constexpr std::size_t wrap_row = 1;
constexpr std::size_t guide_row = 2;
constexpr std::size_t matchparen_row = 4;
constexpr std::size_t lsp_row = 5;

[[nodiscard]] std::size_t index_of(std::int32_t x, std::int32_t y) noexcept
{
    return ((static_cast<std::size_t>(y) * SoftwareTarget::width) + static_cast<std::size_t>(x)) *
           channels;
}

[[nodiscard]] bool pixel_is(const Pixels &pixels, std::int32_t x, std::int32_t y,
                            core::RgbColor color)
{
    const auto at = index_of(x, y);
    return pixels.size() > at + 3 && pixels.at(at) == color.blue &&
           pixels.at(at + 1) == color.green && pixels.at(at + 2) == color.red;
}

// 矩形の中（bitmap に入る所）で color の画素の数。
[[nodiscard]] std::size_t painted_with(const Pixels &pixels, const core::LayoutRect &area,
                                       core::RgbColor color)
{
    std::size_t count = 0;
    for (auto y = std::max(area.top, 0); y < std::min(area.bottom, strip_height); ++y)
    {
        for (auto x = std::max(area.left, 0); x < area.right; ++x)
        {
            count += pixel_is(pixels, x, y, color) ? 1U : 0U;
        }
    }
    return count;
}

[[nodiscard]] app::SettingsRowView row_of(core::SettingsSection section,
                                          const core::SettingsSubject &subject)
{
    return app::SettingsRowView{core::SettingsRow{section, subject},
                                core::settings_row_title(subject),
                                core::settings_row_description(subject),
                                core::settings_row_set_name(subject),
                                false,
                                true,
                                {},
                                std::nullopt,
                                false};
}

[[nodiscard]] app::SettingsView sample_view(std::optional<std::size_t> focused)
{
    app::SettingsView view{};
    for (std::size_t index = 0; index < core::settings_sections.size(); ++index)
    {
        const auto section = core::settings_sections.at(index);
        view.tabs.at(index) =
            app::SettingsSectionTab{section, core::settings_section_title(section), true};
    }
    view.rows.push_back(row_of(core::SettingsSection::display, core::SettingsValue::theme));
    view.rows.back().value = "ubuntu-aubergine";
    view.rows.push_back(row_of(core::SettingsSection::display, core::EditorFeature::wrap));
    view.rows.back().on = true;
    view.rows.push_back(row_of(core::SettingsSection::display, core::EditorFeature::guide));
    view.rows.push_back(row_of(core::SettingsSection::text, core::SettingsValue::font_size));
    view.rows.back().value = "13 pt";
    view.rows.push_back(row_of(core::SettingsSection::features, core::EditorFeature::matchparen));
    view.rows.back().on = true;
    view.rows.back().switchable = false;
    view.rows.back().tier = core::CostTier::low;
    view.rows.push_back(row_of(core::SettingsSection::features, core::EditorFeature::lsp));
    view.rows.back().on = true;
    view.rows.back().tier = core::CostTier::high;
    view.rows.back().background = true;
    view.focused = focused;
    view.section = core::SettingsSection::display;
    view.summary.estimate_us = 841;
    view.summary.high = 1;
    view.summary.heavy.push_back(core::EditorFeature::lsp);
    return view;
}

// 面を幅 width の窓に描く。見たい矩形の上端が bitmap の shown_top に来るよう帯をずらす。
class PanelStrip final
{
  public:
    PanelStrip(SoftwareTarget &target, const SettingsPanelText &text, PaletteRowLayouts &layouts,
               const core::Palette &palette)
        : target_(target), text_(text), layouts_(layouts), palette_(palette)
    {
    }
    // 帯の上端を top に置いた配置。
    [[nodiscard]] core::SettingsLayout layout_of(const app::SettingsView &view, std::int32_t width,
                                                 std::int32_t top) const
    {
        core::SettingsLayout layout{};
        static_cast<void>(target_.painted(
            [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
            {
                const SettingsPanelPainter painter(surface, *brush, text_, layouts_);
                layout = painter.arranged(view, core::LayoutRect{0, top, width, top + band_height});
            }));
        return layout;
    }
    [[nodiscard]] Pixels operator()(const app::SettingsView &view, std::int32_t width,
                                    std::int32_t top) const
    {
        const auto layout = layout_of(view, width, top);
        return target_.painted(
            [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
            {
                SettingsPanelPainter painter(surface, *brush, text_, layouts_);
                painter.paint(view, layout, palette_, heavy);
            });
    }
    // 見えている行 row の上端が bitmap の shown_top に来る帯の上端。
    // 帯の上端を top に置いた選ぶ欄の一覧の配置（幅 wide_width・#1926）。
    [[nodiscard]] std::optional<core::SettingsChoiceLayout>
    choice_layout_of(const app::SettingsView &view, std::int32_t top) const
    {
        const auto layout = layout_of(view, wide_width, top);
        std::optional<core::SettingsChoiceLayout> choice;
        static_cast<void>(target_.painted(
            [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
            {
                const SettingsPanelPainter painter(surface, *brush, text_, layouts_);
                choice = painter.arranged_choice(view, layout);
            }));
        return choice;
    }
    [[nodiscard]] std::int32_t top_showing(const app::SettingsView &view, std::int32_t width,
                                           std::size_t row) const
    {
        return shown_top - row_box(layout_of(view, width, 0), row).box.top;
    }
    [[nodiscard]] static const core::SettingsLayoutItem &row_box(const core::SettingsLayout &layout,
                                                                 std::size_t row)
    {
        return *std::ranges::find_if(
            layout.items, [row](const core::SettingsLayoutItem &item)
            { return item.kind == core::SettingsItemKind::row && item.index == row; });
    }

  private:
    SoftwareTarget &target_;
    const SettingsPanelText &text_;
    PaletteRowLayouts &layouts_;
    const core::Palette &palette_;
};

// 面の地・左の境・面の外（暗幕なし）・文字組みの保持。
void verify_panel(const PanelStrip &strip, PaletteRowLayouts &layouts, const core::Palette &palette)
{
    const auto view = sample_view(std::nullopt);
    const auto layout = strip.layout_of(view, wide_width, 0);
    const auto pixels = strip(view, wide_width, 0);
    expect(layout.panel.left == wide_width - 460 &&
               pixel_is(pixels, layout.panel.left + 6, 4, palette.panel) &&
               pixel_is(pixels, layout.panel.right - 2, 4, palette.panel),
           "the drawer is filled with the panel color");
    expect(pixel_is(pixels, layout.panel.left, 4, palette.panel_border) &&
               pixel_is(pixels, layout.panel.left - 1, 4, black) &&
               pixel_is(pixels, layout.panel.left - 40, 40, black),
           "the left edge is a 1 DIP panel border and nothing is drawn outside the drawer");
    expect(painted_with(pixels, layout.header, palette.text) > 0 &&
               pixel_is(pixels, layout.search.left + 4,
                        (layout.search.top + layout.search.bottom) / 2, palette.background),
           "the title is written and the search field has the background face");
    const auto held = layouts.size();
    static_cast<void>(strip(view, wide_width, 0));
    expect(held > 0 && held <= SettingsPanelPainter::retained && layouts.size() == held,
           "drawing the same panel again makes no new layouts");
}

// 焦点の行の面と、スイッチのオン・オフ。
void verify_rows(const PanelStrip &strip, const core::Palette &palette)
{
    const auto plain = sample_view(std::nullopt);
    const auto top = strip.top_showing(plain, wide_width, wrap_row);
    const auto layout = strip.layout_of(plain, wide_width, top);
    const auto &on_row = PanelStrip::row_box(layout, wrap_row);
    const auto &off_row = PanelStrip::row_box(layout, guide_row);
    const auto probe_x = on_row.box.left + 5;
    const auto probe_y = on_row.box.top + 28;
    const auto unfocused = strip(plain, wide_width, top);
    const auto focused = strip(sample_view(wrap_row), wide_width, top);
    expect(on_row.box.top == shown_top && pixel_is(unfocused, probe_x, probe_y, palette.panel) &&
               pixel_is(focused, probe_x, probe_y, palette.current_line) &&
               pixel_is(focused, probe_x, on_row.box.top - 4, palette.panel) &&
               off_row.box.top == on_row.box.bottom,
           "the focused row lays the current line face and the others stay on the panel");
    // #1929: 設定の行の焦点も text の 1 DIP の枠（言語サーバーの行と同じ形）。
    expect(pixel_is(focused, on_row.box.left + 20, on_row.box.top, palette.text) &&
               !pixel_is(unfocused, on_row.box.left + 20, on_row.box.top, palette.text),
           "the focused settings row has a text frame and an unfocused row has none");
    const auto on_box = core::settings_control_box(layout, on_row);
    const auto on_middle = (on_box.top + on_box.bottom) / 2;
    expect(pixel_is(unfocused, on_box.left + 8, on_middle, palette.accent) &&
               pixel_is(unfocused, on_box.right - 11, on_middle, palette.on_accent),
           "a switch that is on has the accent face with the knob at the right");
    const auto off_top = strip.top_showing(plain, wide_width, guide_row);
    const auto off_layout = strip.layout_of(plain, wide_width, off_top);
    const auto off_box =
        core::settings_control_box(off_layout, PanelStrip::row_box(off_layout, guide_row));
    const auto off_middle = (off_box.top + off_box.bottom) / 2;
    const auto off_pixels = strip(plain, wide_width, off_top);
    expect(pixel_is(off_pixels, off_box.right - 8, off_middle, palette.toggle) &&
               pixel_is(off_pixels, off_box.left + 11, off_middle, palette.on_accent),
           "a switch that is off has the toggle face with the knob at the left");
}

// `.nibrc` の札（D176 の (3)）: panel_border の枠と muted の字。札の無い行には枠が無い。
void verify_badge(const PanelStrip &strip, const core::Palette &palette)
{
    auto view = sample_view(std::nullopt);
    view.rows.at(wrap_row).nibrc_line = 12;
    const auto top = strip.top_showing(view, wide_width, wrap_row);
    const auto layout = strip.layout_of(view, wide_width, top);
    const auto box = core::settings_badge_box(layout, PanelStrip::row_box(layout, wrap_row));
    const auto shown = strip(view, wide_width, top);
    const auto plain = strip(sample_view(std::nullopt), wide_width, top);
    const auto middle = (box.left + box.right) / 2;
    expect(core::width_of(box) > 20 && pixel_is(shown, middle, box.top, palette.panel_border) &&
               pixel_is(shown, middle, box.bottom - 1, palette.panel_border) &&
               painted_with(shown, box, palette.muted) > 0 &&
               painted_with(plain, box, palette.panel_border) == 0,
           "the .nibrc badge is a panel border frame with muted text");
}

// 段の印: high は heavy の色、low は heavy を使わない。切れない機能は語だけ（スイッチの面が無い）。
void verify_tiers(const PanelStrip &strip, const core::Palette &palette)
{
    const auto view = sample_view(std::nullopt);
    const auto high_top = strip.top_showing(view, wide_width, lsp_row);
    const auto high_layout = strip.layout_of(view, wide_width, high_top);
    const auto high = strip(view, wide_width, high_top);
    const auto &high_row = PanelStrip::row_box(high_layout, lsp_row);
    expect(painted_with(high, high_row.box, heavy) >= 3 * 9,
           "a high tier draws three dots in the heavy color");
    const auto low_top = strip.top_showing(view, wide_width, matchparen_row);
    const auto low_layout = strip.layout_of(view, wide_width, low_top);
    const auto low = strip(view, wide_width, low_top);
    const auto &low_row = PanelStrip::row_box(low_layout, matchparen_row);
    const auto fixed = core::settings_control_box(low_layout, low_row);
    expect(painted_with(low, low_row.box, heavy) == 0 &&
               painted_with(low, low_row.box, palette.muted) >= 9 &&
               painted_with(low, fixed, palette.accent) == 0 &&
               painted_with(low, fixed, palette.toggle) == 0 &&
               painted_with(low, fixed, palette.panel) <
                   static_cast<std::size_t>(core::width_of(fixed) * core::height_of(fixed)),
           "a low tier draws a muted dot and an always-on row writes words instead of a switch");
}

// 「言語サーバー」の節の行（#1945）: 「使う」は主ボタンと同じ accent の地と on_accent
// の字・「外す」 は accent を使わない・状態の語は色分けしない（構文の色を使わない・止めた物だけ
// heavy）・押す物の 無い行はボタンを描かない・焦点の行は text の 1 DIP の枠（レビュー M1 / R4）。
void verify_servers(const PanelStrip &strip, const core::Palette &palette)
{
    using State = app::LanguageServerRowState;
    using Action = app::LanguageServerRowAction;
    auto view = sample_view(std::nullopt);
    view.servers = {{"C / C++", "clangd", State::running, R"(C:\LLVM\bin\clangd.exe)", true,
                     Action::remove, "cpp"},
                    {"Python", "pyright-langserver", State::found, R"(C:\npm\langserver.js)", true,
                     Action::use, "python"},
                    {"Go", "gopls", State::missing, "go install gopls", true, Action::none, "go"}};
    view.servers_hidden = 2;
    const std::size_t first = view.rows.size();
    const auto top = strip.top_showing(view, wide_width, first);
    const auto layout = strip.layout_of(view, wide_width, top);
    const auto pixels = strip(view, wide_width, top);
    const auto &running = PanelStrip::row_box(layout, first);
    const auto remove = core::settings_control_box(layout, running);
    expect(
        painted_with(pixels, running.box, heavy) == 0 &&
            painted_with(pixels, remove, palette.accent) == 0 &&
            pixel_is(pixels, remove.left + 4, (remove.top + remove.bottom) / 2, palette.background),
        "a running server writes its state without a state color and Remove has no accent");
    const auto found_top = strip.top_showing(view, wide_width, first + 1);
    const auto found_layout = strip.layout_of(view, wide_width, found_top);
    const auto found = strip(view, wide_width, found_top);
    const auto &usable = PanelStrip::row_box(found_layout, first + 1);
    const auto button = core::settings_control_box(found_layout, usable);
    expect(pixel_is(found, button.left + 4, (button.top + button.bottom) / 2, palette.accent) &&
               painted_with(found, button, palette.on_accent) > 0,
           "Use is the filled primary button: the accent face with an on_accent label");
    const auto missing_top = strip.top_showing(view, wide_width, first + 2);
    const auto missing_layout = strip.layout_of(view, wide_width, missing_top);
    const auto &missing = PanelStrip::row_box(missing_layout, first + 2);
    expect(core::width_of(core::settings_control_box(missing_layout, missing)) == 0 &&
               painted_with(strip(view, wide_width, missing_top), missing.box, palette.accent) == 0,
           "a missing server has no button");
    auto focused = view;
    focused.focused = first + 1;
    const auto ringed = strip(focused, wide_width, found_top);
    expect(pixel_is(ringed, usable.box.left + 20, usable.box.top, palette.text) &&
               pixel_is(ringed, usable.box.left + 5, usable.box.top + 28, palette.current_line),
           "the focused language row has the current line face inside a text frame");
    auto stopped = view;
    stopped.servers.at(0).state = State::stopped;
    expect(painted_with(strip(stopped, wide_width, top), running.box, heavy) > 0,
           "a stopped server writes its state in the heavy (error) color");
}

// #1926: 選ぶ欄の一覧（配色の行に開いた 12 個・今の値 1・選ぼうとしている位置 0）。一覧は値の箱の
// 下に右端をそろえて出て、地は background・選ぼうとしている行は text の枠・今の値の行に ✓（text）・
// 送れるので右端に panel_border の棒・値の箱の枠は text。帯をずらして一覧の上端を bitmap に入れる。
[[nodiscard]] app::SettingsView choice_view()
{
    auto view = sample_view(0);
    std::vector<std::string> choices;
    for (std::size_t index = 0; index < 12; ++index)
    {
        choices.push_back("scheme-" + std::to_string(index));
    }
    view.choice = app::SettingsChoiceView{std::move(choices), 1, 0, 0, {}};
    return view;
}

void verify_choice_list(const PanelStrip &strip, const core::Palette &palette)
{
    const auto view = choice_view();
    const auto first = strip.choice_layout_of(view, 0);
    expect(first.has_value(), "an open list has a layout under the focused value box");
    if (!first.has_value())
    {
        return;
    }
    // 一覧の上端が bitmap の y = 5 に来るよう帯をずらす。
    const auto top = 5 - first.value().panel.top;
    const auto layout = strip.layout_of(view, wide_width, top);
    const auto shifted = strip.choice_layout_of(view, top);
    if (!shifted.has_value())
    {
        return;
    }
    const auto &list = shifted.value();
    const auto pixels = strip(view, wide_width, top);
    const auto box = core::settings_control_box(layout, PanelStrip::row_box(layout, 0));
    const auto chosen = core::settings_choice_row(list, 0);
    const auto current = core::settings_choice_row(list, 1);
    expect(list.panel.top == 5 && list.panel.right == box.right && !list.above && list.rows == 10 &&
               list.panel.top == box.bottom + 4,
           "the list opens under the value box with its right edge on the box");
    expect(pixel_is(pixels, chosen.left + 20, chosen.top, palette.text) &&
               pixel_is(pixels, current.left + 6, (current.top + current.bottom) / 2,
                        palette.background),
           "the row to choose has a text frame on the background of the list");
    // 印の欄の上下 3 画素は除く（選ぼうとしている行の枠の線が通る）。
    const auto inner = [&list](std::size_t index)
    {
        const auto mark = core::settings_choice_mark(list, index);
        return core::LayoutRect{mark.left, mark.top + 3, mark.right, mark.bottom - 3};
    };
    expect(painted_with(pixels, inner(1), palette.text) > 0 &&
               painted_with(pixels, inner(0), palette.text) == 0,
           "only the current choice has a check mark");
    expect(painted_with(pixels, core::settings_choice_thumb(list), palette.panel_border) > 0,
           "a list longer than ten rows has a scroll bar");
}

// 説明の欄（#2523）: 境は下の帯の上と同じ panel_border の線・地は一覧と同じ panel・焦点の行の説明の
// 全文を muted で折り返して書く（言語サーバーの行は 2 行目の全文）。焦点が無ければ空のまま高さを
// 保ち、入り切らない文も箱の外へ出ない。帯をずらして欄の境の線を bitmap の y = 5 に置く。
void verify_description(const PanelStrip &strip, PaletteRowLayouts &layouts,
                        const core::Palette &palette)
{
    auto view = sample_view(std::nullopt);
    view.servers = {{"C / C++", "clangd", app::LanguageServerRowState::running,
                     "C:\\" + std::string(400, 'm') + "\\clangd.exe", true,
                     app::LanguageServerRowAction::remove, "cpp"}};
    view.servers_hidden = 2;
    const auto top = 5 - strip.layout_of(view, wide_width, 0).description_line.top;
    const auto layout = strip.layout_of(view, wide_width, top);
    const auto &box = layout.description;
    const auto third = core::height_of(box) / 3;
    // 欄の n 行目（0 から）の帯。
    const auto line = [&box, third](std::int32_t row)
    {
        return core::LayoutRect{box.left, box.top + (third * row), box.right,
                                box.top + (third * (row + 1))};
    };
    const auto empty = strip(view, wide_width, top);
    expect(layout.description_line.top == 5 && core::height_of(box) == 48 &&
               pixel_is(empty, box.left + 40, 5, palette.panel_border) &&
               pixel_is(empty, box.left + 40, layout.footer_line.top, palette.panel_border) &&
               painted_with(empty, box, palette.panel) ==
                   static_cast<std::size_t>(core::width_of(box) * core::height_of(box)),
           "without a focused row the description keeps its place and stays empty");
    view.focused = wrap_row;
    const auto brief = strip(view, wide_width, top);
    expect(painted_with(brief, line(0), palette.muted) > 0 &&
               painted_with(brief, line(2), palette.muted) == 0,
           "a short description starts at the first line of the box");
    const auto held = layouts.size();
    static_cast<void>(strip(view, wide_width, top));
    expect(layouts.size() == held, "drawing the same description again makes no new layouts");
    view.focused = view.rows.size();
    const auto path = strip(view, wide_width, top);
    const core::LayoutRect below{box.left, box.bottom, box.right, layout.footer_line.top};
    expect(painted_with(path, line(0), palette.muted) > 0 &&
               painted_with(path, line(2), palette.muted) > 0 &&
               painted_with(path, below, palette.panel) ==
                   static_cast<std::size_t>(core::width_of(below) * core::height_of(below)),
           "a language server row shows its second line folded into three lines and no more");
    view.focused = view.rows.size() + 1;
    expect(painted_with(strip(view, wide_width, top), box, palette.muted) == 0,
           "the fold row has no description");
}

// 細い窓（700 DIP 未満）は全幅で、`:set` の名前を描かない。
void verify_narrow(const PanelStrip &strip, const core::Palette &palette)
{
    const auto view = sample_view(std::nullopt);
    const auto wide_top = strip.top_showing(view, wide_width, wrap_row);
    const auto wide_layout = strip.layout_of(view, wide_width, wide_top);
    const auto wide = strip(view, wide_width, wide_top);
    const auto narrow_top = strip.top_showing(view, narrow_width, wrap_row);
    const auto narrow_layout = strip.layout_of(view, narrow_width, narrow_top);
    const auto narrow = strip(view, narrow_width, narrow_top);
    expect(narrow_layout.narrow && narrow_layout.panel.left == 0 &&
               pixel_is(narrow, 2, 4, palette.panel) &&
               pixel_is(narrow, narrow_width - 2, 4, palette.panel) &&
               pixel_is(narrow, narrow_width + 2, 4, black),
           "a narrow window fills its whole width with the panel");
    // `:set` の名前の欄（部品の左 14 DIP から 60 DIP ぶん）。
    const auto named = [](const core::SettingsLayout &layout)
    {
        const auto &row = PanelStrip::row_box(layout, wrap_row);
        const auto box = core::settings_control_box(layout, row);
        return core::LayoutRect{box.left - 14 - 60, row.box.top, box.left - 14, row.box.bottom};
    };
    const auto wide_area = named(wide_layout);
    const auto narrow_area = named(narrow_layout);
    const auto full = [](const core::LayoutRect &area)
    {
        return static_cast<std::size_t>(core::width_of(area) *
                                        (std::min(area.bottom, strip_height) - area.top));
    };
    expect(painted_with(wide, wide_area, palette.panel) < full(wide_area) &&
               painted_with(narrow, narrow_area, palette.panel) == full(narrow_area),
           "the :set name is written in the drawer and hidden in the narrow panel");
}

// 鍵の振り分けの表。面の中は Vim のモードでも同じで、ここに無い鍵は捨てる。
void verify_keys()
{
    using nenenib::ui::win32::settings_key_action;
    using nenenib::ui::win32::settings_section_key;
    using Row = std::pair<WPARAM, SettingsKeyAction>;
    constexpr std::array<Row, 13> plain{{
        {VK_ESCAPE, SettingsKeyAction::close},
        {VK_UP, SettingsKeyAction::step_up},
        {VK_DOWN, SettingsKeyAction::step_down},
        {VK_TAB, SettingsKeyAction::step_down},
        {VK_PRIOR, SettingsKeyAction::page_up},
        {VK_NEXT, SettingsKeyAction::page_down},
        {VK_HOME, SettingsKeyAction::first},
        {VK_END, SettingsKeyAction::last},
        {VK_RETURN, SettingsKeyAction::change},
        {VK_LEFT, SettingsKeyAction::previous_value},
        {VK_RIGHT, SettingsKeyAction::next_value},
        {VK_BACK, SettingsKeyAction::erase},
        // 文字の鍵（Vim の j）と F1 は WM_KEYDOWN では何もしない（文字は WM_CHAR が探す欄へ）。
        {'J', SettingsKeyAction::swallow},
    }};
    bool matched = true;
    for (const auto &[key, action] : plain)
    {
        matched = matched && settings_key_action(key, false, false) == action;
    }
    expect(matched && settings_key_action(VK_TAB, false, true) == SettingsKeyAction::step_up &&
               settings_key_action(VK_F1, false, false) == SettingsKeyAction::swallow,
           "the keys of the open panel move the focus, change the value, erase or close");
    expect(settings_key_action(VK_OEM_COMMA, true, false) == SettingsKeyAction::close &&
               settings_key_action('Z', true, false) == SettingsKeyAction::revert &&
               settings_key_action('S', true, false) == SettingsKeyAction::swallow &&
               settings_key_action(VK_TAB, true, false) == SettingsKeyAction::swallow &&
               settings_key_action(VK_OEM_COMMA, false, false) == SettingsKeyAction::swallow,
           "Ctrl+, closes, Ctrl+Z reverts and other Ctrl keys do not reach the text");
    expect(settings_section_key('1', true) == std::optional<std::size_t>{0} &&
               settings_section_key('6', true) == std::optional<std::size_t>{5} &&
               !settings_section_key('7', true).has_value() &&
               !settings_section_key('1', false).has_value(),
           "Ctrl+1 to Ctrl+6 jump to the sections");
    const auto chord = nenenib::ui::win32::operation_chord(VK_OEM_COMMA, true, false);
    const auto shifted = nenenib::ui::win32::operation_chord(VK_OEM_COMMA, true, true);
    expect(chord.has_value() &&
               core::operation_for(chord.value(), core::EditMode::vim) ==
                   std::optional{core::EditorOperation::open_settings} &&
               core::operation_for(chord.value(), core::EditMode::ordinary) ==
                   std::optional{core::EditorOperation::open_settings} &&
               shifted.has_value() &&
               !core::operation_for(shifted.value(), core::EditMode::ordinary).has_value(),
           "Ctrl+, opens the settings in both modes and Ctrl+Shift+, does nothing");
}
} // namespace

namespace
{
// いちばん大きい面: 表の全部の行・本物の配色の一覧（約 126 個の名前の幅を測る）・言語サーバーの節を
// 開いた 20 行（#1926 のレビュー R4 c）。全部が行の領域に入る高い帯で 2 回描き、2 回目に文字組みを
// 作らず、保持が上限に届いていない（捨てて作り直していない）。
[[nodiscard]] app::SettingsView largest_view()
{
    using State = app::LanguageServerRowState;
    using Action = app::LanguageServerRowAction;
    auto view = sample_view(0);
    const auto settings = core::default_editor_settings();
    view.rows.clear();
    for (const auto &row : core::settings_rows)
    {
        view.rows.push_back(row_of(row.section, row.subject));
        if (std::holds_alternative<core::SettingsValue>(row.subject))
        {
            view.rows.back().value =
                core::settings_value_text(settings, std::get<core::SettingsValue>(row.subject),
                                          core::DisplayLanguage::japanese);
        }
    }
    for (std::size_t index = 0; index < 20; ++index)
    {
        const auto name = "language-" + std::to_string(index);
        view.servers.push_back({name, "server-" + std::to_string(index), State::running,
                                R"(C:\tools\)" + name + R"(\bin\server.exe)", true, Action::remove,
                                name});
    }
    view.choice = app::SettingsChoiceView{
        core::settings_choice_texts(settings, core::SettingsValue::theme, std::nullopt,
                                    core::DisplayLanguage::japanese),
        0,
        0,
        0,
        {}};
    return view;
}

void verify_largest_panel_fits(SoftwareTarget &target, const SettingsPanelText &text)
{
    auto view = largest_view();
    const auto palette = core::palette_for(core::Appearance::dark);
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    const auto paint = [&]
    {
        static_cast<void>(target.painted(
            [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
            {
                SettingsPanelPainter painter(surface, *brush, text, layouts);
                const auto layout =
                    painter.arranged(view, core::LayoutRect{0, 0, wide_width, 8000});
                painter.paint(view, layout, palette, heavy);
            }));
    };
    paint();
    const auto held = layouts.size();
    paint();
    expect(view.choice.has_value() && view.choice.value().choices.size() > 100 && held > 0 &&
               held < SettingsPanelPainter::retained && layouts.size() == held,
           "the largest panel with the color scheme list fits the layout cache without evictions");
    // 焦点が全部の行を通ると、説明の欄の文字組みが行の数だけ増える（#2523）。それでも上限に届かない。
    const auto rows = view.rows.size() + view.servers.size();
    for (std::size_t row = 0; row < rows; ++row)
    {
        view.focused = row;
        paint();
    }
    std::printf("settings panel layouts: %zu, after every focus %zu\n", held, layouts.size());
    expect(layouts.size() > held && layouts.size() < SettingsPanelPainter::retained,
           "walking the focus over every row still fits the layout cache");
}
// #2262: 行の名前は `:set` の名前に押されて切れない（名前を先に取り、`:set` の名前の側を切る）。
// 1 行の箱の決まり: 名前と段の印の箱は要る幅以上・2 つの箱は重ならない・`:set` の名前は入り切れば
// 全部（レビュー m2）・切るときは「…」の幅以上か描かない（レビュー m1）。決まりを破れば値なし、
// 守れば `:set` の名前を切ったか。
[[nodiscard]] std::optional<bool> title_row_cut(const SettingsPanelPainter &painter,
                                                const app::SettingsRowView &row,
                                                const core::SettingsLayout &layout,
                                                const core::SettingsLayoutItem &item)
{
    const auto [name, named] = painter.row_title_boxes(row, layout, item);
    const auto need = painter.row_title_need(row);
    const auto full = painter.set_name_width(row);
    const auto spare =
        (named.right - name.left) - need - core::to_pixels(core::settings_row_gap_dips, layout.dpi);
    const auto shown = core::width_of(named);
    const bool kept = core::width_of(name) >= need && named.left >= name.right &&
                      (spare < full || shown == full) &&
                      (shown == 0 || shown >= painter.set_name_floor());
    return kept ? std::optional{shown < full} : std::nullopt;
}

// 名前の行の箱を測った数と、`:set` の名前を切った数（決まりを破る行が 1 つでもあれば値なし）。
using TitleCount = std::optional<std::pair<std::size_t, std::size_t>>;

[[nodiscard]] TitleCount titles_in(const SettingsPanelPainter &painter,
                                   const app::SettingsView &view,
                                   const core::SettingsLayout &layout)
{
    std::size_t measured = 0;
    std::size_t cut = 0;
    for (const auto &item : layout.items)
    {
        // 言語サーバーの節の行も row で、番号は設定の行の後ろ（#1945）。
        if (item.kind != core::SettingsItemKind::row || item.index >= view.rows.size())
        {
            continue;
        }
        const auto row_cut = title_row_cut(painter, view.rows.at(item.index), layout, item);
        if (!row_cut.has_value())
        {
            return std::nullopt;
        }
        cut += row_cut.value() ? 1U : 0U;
        ++measured;
    }
    return std::pair{measured, cut};
}

// 全部の行の面で、機能の行にいちばん長い段の語（「重い・裏」）を添えた物。
[[nodiscard]] app::SettingsView tiered_view()
{
    auto view = largest_view();
    for (auto &row : view.rows)
    {
        if (row.row.section == core::SettingsSection::features)
        {
            row.tier = core::CostTier::high;
            row.background = true;
        }
    }
    return view;
}

// 1 つの言語と dpi で行を測る。細くない窓の面は幅 460 DIP の固定なので、窓は `:set` の名前を描く
// いちばん狭い 700 DIP の 1 つ（広い窓も同じ面の幅・レビュー m2）。
[[nodiscard]] TitleCount titles_at(SoftwareTarget &target, IDWriteFactory &factory,
                                   std::uint32_t scale_dpi,
                                   std::pair<core::DisplayLanguage, const wchar_t *> language)
{
    SettingsPanelFormats formats;
    if (!formats.made(factory, {L"Segoe UI", L"Consolas"}, static_cast<float>(scale_dpi) / 96.0F,
                      language.second))
    {
        return std::nullopt;
    }
    const auto text = formats.text(&factory, scale_dpi, language.first);
    const auto view = tiered_view();
    const std::int32_t window = (700 * static_cast<std::int32_t>(scale_dpi)) / 96;
    TitleCount counted;
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            const SettingsPanelPainter painter(surface, *brush, text, layouts);
            const auto layout = painter.arranged(view, core::LayoutRect{0, 0, window, 8000});
            counted = layout.narrow ? std::nullopt : titles_in(painter, view, layout);
        }));
    return counted;
}

// #2262 の続き: 3 言語 × 96 と 120 dpi の全部の行。切る行と全部を描く行の両方が在る事も見る。
void verify_titles_before_set_names(SoftwareTarget &target, IDWriteFactory &factory)
{
    using Tagged = std::pair<core::DisplayLanguage, const wchar_t *>;
    constexpr std::array<Tagged, 3> languages{
        {{core::DisplayLanguage::japanese, L"ja-jp"},
         {core::DisplayLanguage::english, L"en-us"},
         {core::DisplayLanguage::simplified_chinese, L"zh-cn"}}};
    std::size_t measured = 0;
    std::size_t cut = 0;
    bool kept = true;
    for (const std::uint32_t scale_dpi : {std::uint32_t{96}, std::uint32_t{120}})
    {
        for (const auto &language : languages)
        {
            const auto counted = titles_at(target, factory, scale_dpi, language);
            kept = kept && counted.has_value();
            measured += counted.value_or(std::pair<std::size_t, std::size_t>{}).first;
            cut += counted.value_or(std::pair<std::size_t, std::size_t>{}).second;
        }
    }
    expect(kept && measured == core::settings_rows.size() * 6 && cut > 0 && cut < measured,
           "every row name fits before the :set name, which is whole when it fits, in three "
           "languages at 96 and 120 dpi");
}

// 欄の大きさの箱に組んだ文の、見えている行の数と、その最後の行が切られたか（isTrimmed）。
// DirectWrite は切って隠した行も高さ 0 で返すので、その行は数えない。
[[nodiscard]] std::pair<UINT32, bool> last_line_of(const SettingsPanelPainter &painter,
                                                   IDWriteTextFormat *format, std::string_view said,
                                                   std::int32_t width)
{
    const core::LayoutRect box{
        0, 0, width, core::settings_description_lines * core::settings_description_line_dips};
    const auto shown = painter.block(said, format, box);
    std::array<DWRITE_LINE_METRICS, 64> lines{};
    UINT32 count = 0;
    if (shown == nullptr ||
        FAILED(shown->GetLineMetrics(lines.data(), static_cast<UINT32>(lines.size()), &count)) ||
        count == 0)
    {
        return {0, false};
    }
    const auto seen = static_cast<std::size_t>(std::ranges::count_if(
        lines, [](const DWRITE_LINE_METRICS &line) { return line.height > 0.0F; }));
    return {static_cast<UINT32>(seen), seen > 0 && lines.at(seen - 1).isTrimmed != FALSE};
}

// 欄に入り切らない文は 3 行目の末尾を「…」で切り、入る文は切らない（#2523）。画素は箱の切り抜きでも
// 同じに見えるので、文字組みの行の数と切られた印を見る。
void verify_description_trimmed(SoftwareTarget &target, const SettingsPanelText &text)
{
    std::string words;
    for (std::size_t index = 0; index < 100; ++index)
    {
        words += "word ";
    }
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    std::pair<UINT32, bool> overflowing{};
    std::pair<UINT32, bool> fitting{};
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            const SettingsPanelPainter painter(surface, *brush, text, layouts);
            overflowing = last_line_of(painter, text.note, words, 415);
            fitting = last_line_of(painter, text.note, "a short description", 415);
        }));
    std::printf("settings description: %u lines, trimmed %d\n", overflowing.first,
                overflowing.second ? 1 : 0);
    expect(overflowing == std::pair<UINT32, bool>{3, true} &&
               fitting == std::pair<UINT32, bool>{1, false},
           "a description longer than three lines ends the third with an ellipsis");
}

// 欄に入り切らないパス: 区切りの多い物・区切りの無い長い名前の物・日本語の入る物。
[[nodiscard]] std::array<std::string, 3> long_server_paths()
{
    std::string deep = "C:";
    for (std::size_t index = 0; index < 40; ++index)
    {
        deep += "\\folder" + std::to_string(index);
    }
    return {deep + "\\clangd.exe", "C:\\" + std::string(400, 'm') + "\\clangd.exe",
            deep + "\\道具の置き場" + deep + "\\clangd.exe"};
}

// 幅 width の欄で、先頭側を「…」で省いた 3 行に実行ファイルの名前が残り、末尾は切られない。
[[nodiscard]] bool keeps_server_names(const SettingsPanelPainter &painter,
                                      IDWriteTextFormat *format, std::int32_t width)
{
    return std::ranges::all_of(long_server_paths(),
                               [&painter, format, width](const std::string &path)
                               {
                                   const core::LayoutRect box{0, 0, width, 48};
                                   const auto tail = painter.tail_lines(path, format, box);
                                   const auto shown = painter.block_tail(path, format, box);
                                   DWRITE_TEXT_METRICS metrics{};
                                   return tail.starts_with("…") && tail.ends_with("\\clangd.exe") &&
                                          shown != nullptr &&
                                          SUCCEEDED(shown->GetMetrics(&metrics)) &&
                                          metrics.lineCount == 3 && metrics.height <= 48.0F &&
                                          metrics.width <= static_cast<float>(width);
                               });
}

// 幅 width で折り返した全文の高さ（切らない）。組めなければ値なし。
[[nodiscard]] std::optional<float> folded_height(IDWriteFactory &factory, IDWriteTextFormat *format,
                                                 std::string_view said, std::int32_t width)
{
    const auto wide = core::to_utf16(said).value_or(std::wstring{});
    Microsoft::WRL::ComPtr<IDWriteTextLayout> shown;
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(factory.CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()), format,
                                        static_cast<float>(width), 4096.0F, &shown)) ||
        FAILED(shown->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP)) ||
        FAILED(shown->GetMetrics(&metrics)) || metrics.height <= 0.0F)
    {
        return std::nullopt;
    }
    return metrics.height;
}

// 語の境で折ると 3 行を超え、字の間で折ると 3 行に入るパス（空白のある物）。入り方は字体で変わる
// ので、語の長さと数を変えて探す。
[[nodiscard]] std::vector<std::string>
paths_fitting_by_characters(const SettingsPanelPainter &painter, const SettingsPanelText &text,
                            const core::LayoutRect &box)
{
    std::vector<std::string> found;
    for (std::size_t index = 0; index < 400; ++index)
    {
        std::string path = "C:";
        for (std::size_t word = 0; word < 2 + index % 20; ++word)
        {
            path += " " + std::string(8 + index / 20, 'm');
        }
        path += "\\clangd.exe";
        const auto height = folded_height(*text.dwrite, text.mono, path, core::width_of(box));
        if (height.value_or(0.0F) > static_cast<float>(core::height_of(box)) &&
            painter.tail_lines(path, text.mono, box) == path)
        {
            found.push_back(path);
        }
    }
    return found;
}

// 省かずに字の間で折り直す道: 同じ文と箱を 2 通りに折るので、保持の鍵が折り方を分けないと、先に
// 語の境で折った高い文字組みが返って欄からはみ出す。
void verify_description_path_refolded(SoftwareTarget &target, const SettingsPanelText &text)
{
    constexpr core::LayoutRect box{0, 0, 316, 48};
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    std::size_t tried = 0;
    std::ptrdiff_t over = 0;
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            const SettingsPanelPainter painter(surface, *brush, text, layouts);
            const auto paths = paths_fitting_by_characters(painter, text, box);
            tried = paths.size();
            over = std::ranges::count_if(
                paths,
                [&painter, &text, &box](const std::string &path)
                {
                    const auto shown = painter.block_tail(path, text.mono, box);
                    DWRITE_TEXT_METRICS metrics{};
                    return shown == nullptr || FAILED(shown->GetMetrics(&metrics)) ||
                           metrics.height > static_cast<float>(core::height_of(box));
                });
        }));
    std::printf("settings paths refolded: %zu tried, %td over the box\n", tried, over);
    expect(tried > 0 && over == 0, "a path refolded between characters stays inside the box");
}

// 言語サーバーの長いパスは、欄でも先頭側を省いて実行ファイルの名前を残す（#2532・D206）。引き出しの
// 欄（415 DIP）と細い窓の欄（316 DIP）で見る。
void verify_description_path_tail(SoftwareTarget &target, const SettingsPanelText &text)
{
    const std::string brief = "C:\\tools\\clangd.exe";
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    bool kept = false;
    bool whole = false;
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            const SettingsPanelPainter painter(surface, *brush, text, layouts);
            kept = keeps_server_names(painter, text.mono, 415) &&
                   keeps_server_names(painter, text.mono, 316);
            whole = painter.tail_lines(brief, text.mono, core::LayoutRect{0, 0, 316, 48}) == brief;
        }));
    expect(kept, "a long server path keeps its file name in three lines, cut at the head");
    expect(whole, "a server path that fits the description is left whole");
}

// 描いた欄でも同じ: 頭だけ違う長いパスは同じ画素、名前の違うパスは違う画素になる。入れ方の命令
// （見つからない行）は今までどおり頭を残し、末尾を切る。
void verify_description_path_painted(const PanelStrip &strip)
{
    using State = app::LanguageServerRowState;
    const auto painted = [&strip](State state, const std::string &detail)
    {
        auto view = sample_view(std::nullopt);
        view.servers = {
            {"C / C++", "clangd", state, detail, true, app::LanguageServerRowAction::none, "cpp"}};
        view.focused = view.rows.size();
        const auto top = 5 - strip.layout_of(view, wide_width, 0).description_line.top;
        return strip(view, wide_width, top);
    };
    const std::string deep(400, 'm');
    const auto found = painted(State::found, "C:\\a" + deep + "\\clangd.exe");
    expect(found == painted(State::found, "D:\\b" + deep + "\\clangd.exe") &&
               found != painted(State::found, "C:\\a" + deep + "\\server.exe"),
           "the description of a found server shows the tail of its path");
    std::string words;
    for (std::size_t index = 0; index < 100; ++index)
    {
        words += " word";
    }
    const auto missing = painted(State::missing, "npm" + words + " clangd");
    expect(missing != painted(State::missing, "pip" + words + " clangd") &&
               missing == painted(State::missing, "npm" + words + " server"),
           "the description of a missing server still shows the head of its command");
}

// 1 つの字体と言語と dpi で、窓の幅と dpi の組 window のとき、説明の全文が欄（3 行）に入らない行の
// 数。入らない行は高さを出す。
[[nodiscard]] std::size_t descriptions_over(IDWriteFactory &factory, const wchar_t *face,
                                            std::pair<std::int32_t, std::uint32_t> window,
                                            std::pair<core::DisplayLanguage, const wchar_t *> tag)
{
    const auto [window_dips, scale_dpi] = window;
    SettingsPanelFormats formats;
    if (!formats.made(factory, {face, L"Consolas"}, static_cast<float>(scale_dpi) / 96.0F,
                      tag.second))
    {
        return core::settings_rows.size();
    }
    const core::LayoutRect area{0, 0, core::to_pixels(window_dips, scale_dpi),
                                core::to_pixels(1000, scale_dpi)};
    const auto box = core::settings_layout(core::SettingsLayoutRequest{
                                               area, scale_dpi, {}, core::SettingsTextWidths{}, 0})
                         .description;
    auto *const note = formats.text(&factory, scale_dpi, tag.first).note;
    const auto room = static_cast<float>(core::height_of(box));
    std::size_t over = 0;
    for (const auto &row : core::settings_rows)
    {
        const std::string said{
            core::ui_text(core::settings_row_description(row.subject), tag.first)};
        const auto height = folded_height(factory, note, said, core::width_of(box));
        if (height.value_or(room + 1.0F) > room)
        {
            std::printf("description over three lines: box %d x %.0f, height %.1f: %s\n",
                        core::width_of(box), static_cast<double>(room),
                        static_cast<double>(height.value_or(0.0F)), said.c_str());
            ++over;
        }
    }
    return over;
}

// 1 つの字体と窓の幅で、説明の全文が欄に入らない行の数（3 言語 × 3 つの dpi の合計）。
[[nodiscard]] std::size_t descriptions_over_in(IDWriteFactory &factory, const wchar_t *face,
                                               std::int32_t window_dips)
{
    using Tagged = std::pair<core::DisplayLanguage, const wchar_t *>;
    constexpr std::array<Tagged, 3> languages{
        {{core::DisplayLanguage::japanese, L"ja-jp"},
         {core::DisplayLanguage::english, L"en-us"},
         {core::DisplayLanguage::simplified_chinese, L"zh-cn"}}};
    std::size_t over = 0;
    for (const std::uint32_t scale_dpi : {96U, 120U, 144U})
    {
        for (const auto &language : languages)
        {
            over += descriptions_over(factory, face, {window_dips, scale_dpi}, language);
        }
    }
    return over;
}

// #2523 / #2532: 表の全部の行の説明が、引き出しの欄（415 DIP）でも、いちばん細い窓（幅 360 DIP・
// 欄 316 DIP・D206）でも、3 行に「…」無しで入る。製品の字体
// Segoe UI Variable Text（Windows 11）と、無い機械で使う Segoe UI の両方。
void verify_descriptions_fit(IDWriteFactory2 &factory)
{
    expect(descriptions_over_in(factory, L"Segoe UI", 1000) == 0,
           "every row description fits the three lines of the drawer's description box");
    expect(descriptions_over_in(factory, L"Segoe UI", 360) == 0,
           "every row description fits three lines in the narrowest window");
    if (!installed(factory, L"Segoe UI Variable Text"))
    {
        unmeasured("the descriptions in the product font need Segoe UI Variable Text");
        return;
    }
    expect(descriptions_over_in(factory, L"Segoe UI Variable Text", 1000) == 0,
           "every row description fits the description box in the product font too");
    expect(descriptions_over_in(factory, L"Segoe UI Variable Text", 360) == 0,
           "every row description fits three lines in the narrowest window in the product font");
}

// 描いた後の答えのつなぎ（#2523）: 配置が変わって寄せた frame だけが合図の意図を 1
// つ持ち、取り出すと 空になる。その送りを application が置いた次の frame は動かない（frame
// を作り続けない）。
void verify_placement_settles_once(SoftwareTarget &target, const SettingsPanelText &text)
{
    auto view = largest_view();
    view.choice.reset();
    view.focused = 0;
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    SettingsPlacement placement;
    const auto place = [&](std::int32_t bottom)
    {
        static_cast<void>(target.painted(
            [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
            {
                const SettingsPanelPainter painter(surface, *brush, text, layouts);
                static_cast<void>(
                    placement.place(painter, view, core::LayoutRect{0, 0, wide_width, bottom}));
            }));
        return placement.layout().value();
    };
    const auto tall = place(band_height);
    expect(!placement.take_settled().has_value(), "the first placement has nothing to settle");
    // 高い窓の行の領域のいちばん下に全部見えている行へ焦点を移し、窓を縮める。
    for (const auto &item : tall.items)
    {
        if (item.kind == core::SettingsItemKind::row && item.box.bottom <= tall.list.bottom)
        {
            view.focused = item.index;
        }
    }
    static_cast<void>(place(band_height));
    const bool quiet = !placement.take_settled().has_value();
    const auto drawn = place(700);
    const auto settled = placement.take_settled();
    expect(quiet && settled.has_value() &&
               settled.value_or(app::SettingsScrollSettled{}).top == drawn.scroll &&
               drawn.scroll > 0,
           "shrinking the window settles the scroll that was drawn");
    expect(!placement.take_settled().has_value(), "the settled scroll is handed over once");
    view.scroll = drawn.scroll;
    const auto next = place(700);
    expect(next.scroll == drawn.scroll && !placement.take_settled().has_value(),
           "the frame after the settled scroll does not move again");
    placement.reset();
    expect(!placement.layout().has_value() && !placement.take_settled().has_value(),
           "closing the panel forgets the placement");
}
} // namespace

void verify_settings_panel_paint()
{
    verify_keys();
    SoftwareTarget target;
    const auto factory = directwrite_factory();
    if (!target.ready() || factory == nullptr)
    {
        unmeasured("the settings panel needs WIC and DirectWrite");
        return;
    }
    if (!installed(*factory.Get(), L"Segoe UI") || !installed(*factory.Get(), L"Consolas"))
    {
        unmeasured("the settings panel pixels need Segoe UI and Consolas");
        return;
    }
    SettingsPanelFormats formats;
    if (!formats.made(*factory.Get(), {L"Segoe UI", L"Consolas"}, 1.0F, L"ja-jp"))
    {
        unmeasured("the settings panel formats could not be made");
        return;
    }
    const auto text = formats.text(factory.Get(), dpi, core::DisplayLanguage::japanese);
    for (const auto appearance : {core::Appearance::dark, core::Appearance::light})
    {
        const auto palette = core::palette_for(appearance);
        PaletteRowLayouts layouts{SettingsPanelPainter::retained};
        const PanelStrip strip(target, text, layouts, palette);
        verify_panel(strip, layouts, palette);
        verify_rows(strip, palette);
        verify_tiers(strip, palette);
        verify_badge(strip, palette);
        verify_narrow(strip, palette);
        verify_description(strip, layouts, palette);
        verify_description_path_painted(strip);
        verify_servers(strip, palette);
        verify_choice_list(strip, palette);
    }
    // accent が背景に近いテーマ（synthwave-84 の accent は選択範囲の地の色）でも「使う」と焦点が
    // 見える形のまま（レビュー M1）。
    const auto &faint = core::theme_of(core::BuiltinTheme::synthwave_84).ui;
    PaletteRowLayouts layouts{SettingsPanelPainter::retained};
    verify_servers(PanelStrip(target, text, layouts, faint), faint);
    verify_largest_panel_fits(target, text);
    verify_titles_before_set_names(target, *factory.Get());
    verify_description_trimmed(target, text);
    verify_description_path_tail(target, text);
    verify_description_path_refolded(target, text);
    verify_placement_settles_once(target, text);
    verify_descriptions_fit(*factory.Get());
}
} // namespace nenenib::tests::ui
