// scope `--settings-panel` の単体テスト（施主決定 D102 の右の引き出し・ADR 0170 の決定 5・#1836）。
// 配置 core::settings_layout（幅 1280 の引き出し・700 DIP 未満の全幅・札の折り返し・高さが足りない
// ときの送りと切り詰め）・当たり settings_hit（✕・札・組・行・選ぶ欄・段の上下・領域の外へ送られた
// 行は当たらない）・焦点の追従とホイールとページの送り・行の焦点と送りの意図・操作 open_settings の
// 鍵。時計・ファイル・乱数の種を読まない。
#include "ChangeSetting.hpp"
#include "CloseSettings.hpp"
#include "DevicePixels.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorOperation.hpp"
#include "FeatureCosts.hpp"
#include "FocusSettingsRow.hpp"
#include "KeyChord.hpp"
#include "LayoutRect.hpp"
#include "OpenSettings.hpp"
#include "OpenSettingsChoice.hpp"
#include "OperationBindings.hpp"
#include "OperationKey.hpp"
#include "ReadNibrc.hpp"
#include "Scopes.hpp"
#include "ScrollSettings.hpp"
#include "SettingsControl.hpp"
#include "SettingsItemKind.hpp"
#include "SettingsLayout.hpp"
#include "SettingsLayoutItem.hpp"
#include "SettingsLayoutRequest.hpp"
#include "SettingsLayoutRow.hpp"
#include "SettingsPanel.hpp"
#include "SettingsPart.hpp"
#include "SettingsRows.hpp"
#include "SettingsScrollSettled.hpp"
#include "SettingsSection.hpp"
#include "SettingsTarget.hpp"
#include "SettingsTextWidths.hpp"
#include "SettingsValue.hpp"
#include "SettingsView.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr std::uint32_t dpi = 96;
// タイトルバー 40・ステータスバー 28 の窓（1280 × 800）の、面を置ける帯。
constexpr core::LayoutRect wide_area{0, 40, 1280, 772};
constexpr core::SettingsTextWidths short_widths{{40, 40, 40, 20, 40, 60}, {60, 60, 60}, 50, 40};

// 表の全部の行（探す欄が空のときに見えている行）。切れない機能は「常にオン」。
[[nodiscard]] std::vector<core::SettingsLayoutRow> every_row()
{
    std::vector<core::SettingsLayoutRow> rows;
    for (const auto &row : core::settings_rows)
    {
        const bool feature = std::holds_alternative<core::EditorFeature>(row.subject);
        const bool switchable =
            feature && core::feature_switchable(std::get<core::EditorFeature>(row.subject));
        rows.push_back(core::SettingsLayoutRow{row.section,
                                               core::settings_control_of(row.subject, switchable)});
    }
    return rows;
}

[[nodiscard]] core::SettingsLayout laid(std::span<const core::SettingsLayoutRow> rows,
                                        const core::LayoutRect &area, std::int32_t scroll)
{
    return core::settings_layout(
        core::SettingsLayoutRequest{area, dpi, rows, short_widths, scroll});
}

[[nodiscard]] std::size_t count_of(const core::SettingsLayout &layout, core::SettingsItemKind kind)
{
    return static_cast<std::size_t>(
        std::ranges::count(layout.items, kind, &core::SettingsLayoutItem::kind));
}

[[nodiscard]] const core::SettingsLayoutItem &row_item(const core::SettingsLayout &layout,
                                                       std::size_t row)
{
    return *std::ranges::find_if(
        layout.items, [row](const core::SettingsLayoutItem &item)
        { return item.kind == core::SettingsItemKind::row && item.index == row; });
}

// 部品 control を持つ最初の行の番号。
[[nodiscard]] std::size_t row_with(std::span<const core::SettingsLayoutRow> rows,
                                   core::SettingsControl control)
{
    return static_cast<std::size_t>(
        std::ranges::find(rows, control, &core::SettingsLayoutRow::control) - rows.begin());
}

[[nodiscard]] core::SettingsTarget hit_centre(const core::SettingsLayout &layout,
                                              const core::LayoutRect &box)
{
    return core::settings_hit(layout, (box.left + box.right) / 2, (box.top + box.bottom) / 2);
}

// `.nibrc` の札（D176 の (3)）: 名前の右に 8 DIP 空けて置き、入り切らなければ右端の部品の手前で
// 止める。札の上だけが row_badge で、札の無い行には当たりが無い。
void verify_badge()
{
    auto rows = every_row();
    const auto choice = row_with(rows, core::SettingsControl::choice);
    rows.at(choice).title = 60;
    rows.at(choice).badge = 70;
    const auto layout = laid(rows, wide_area, 0);
    const auto &item = row_item(layout, choice);
    const auto box = core::settings_badge_box(layout, item);
    expect(box.left == item.box.left + 12 + 60 + 8 && core::width_of(box) == 70 &&
               core::height_of(box) == 18 &&
               hit_centre(layout, box) ==
                   core::SettingsTarget{core::SettingsPart::row_badge, choice} &&
               core::settings_hit(layout, box.left - 4, box.top + 9) ==
                   core::SettingsTarget{core::SettingsPart::row, choice},
           "the .nibrc badge sits right after the title and only it is the badge");
    rows.at(choice).title = 900;
    const auto tight = laid(rows, wide_area, 0);
    const auto &squeezed = row_item(tight, choice);
    expect(core::settings_badge_box(tight, squeezed).right ==
                   core::settings_control_box(tight, squeezed).left - 14 &&
               core::width_of(core::settings_badge_box(tight, squeezed)) == 70 &&
               core::width_of(core::settings_badge_box(tight, row_item(tight, choice + 1))) == 0,
           "a long title gives way to the badge and other rows have none");
}

// 幅 1280 の窓は右に 460 DIP の引き出し。見出し・探す欄・札・行の領域・下の帯の順に並ぶ。
void verify_drawer()
{
    const auto rows = every_row();
    const auto layout = laid(rows, wide_area, 0);
    expect(layout.panel == core::LayoutRect{820, 40, 1280, 772} && !layout.narrow &&
               layout.border == core::LayoutRect{820, 40, 821, 772},
           "a wide window puts a 460 DIP drawer at the right with a 1 DIP border");
    expect(layout.close == core::LayoutRect{1230, 56, 1262, 88} &&
               layout.search == core::LayoutRect{839, 98, 1262, 134},
           "the header holds the close mark and the search field sits under it");
    expect(layout.chips.at(0) == core::LayoutRect{839, 144, 901, 170} &&
               layout.chips.at(5).top == 144 && layout.divider.top == 180 &&
               layout.list.top == 181 && layout.list.bottom == 644,
           "the six chips fit one line and the list runs from the divider to the description");
    expect(layout.footer_line == core::LayoutRect{821, 713, 1280, 714} &&
               layout.close_button == core::LayoutRect{1178, 726, 1262, 760} &&
               layout.revert.right == 1170 && core::width_of(layout.revert) == 84,
           "the footer holds the two buttons at the right, each at least 84 DIP wide");
    expect(count_of(layout, core::SettingsItemKind::row) == rows.size() &&
               count_of(layout, core::SettingsItemKind::summary) == 1 &&
               count_of(layout, core::SettingsItemKind::summary_note) == 1 &&
               count_of(layout, core::SettingsItemKind::empty) == 0 &&
               layout.items.front().kind == core::SettingsItemKind::heading &&
               layout.items.front().box.top == 189,
           "every row is listed under its section heading, with one summary for features");
    const auto &first = row_item(layout, 0);
    expect(core::height_of(first.box) == 56 && first.box.left == 831 && first.box.right == 1270,
           "a row is 56 DIP high and reaches 10 DIP from the drawer edges");
}

// 行の右端の部品の大きさと、要約の中の組のボタン。
void verify_controls()
{
    const auto rows = every_row();
    const auto layout = laid(rows, wide_area, 0);
    const auto &toggled = row_item(layout, row_with(rows, core::SettingsControl::toggle));
    const auto switch_box = core::settings_control_box(layout, toggled);
    expect(core::width_of(switch_box) == 40 && core::height_of(switch_box) == 22 &&
               switch_box.right == toggled.box.right - 12,
           "a switch is 40 x 22 DIP at the right inside of the row");
    const auto &stepped = row_item(layout, row_with(rows, core::SettingsControl::stepper));
    const auto value_box = core::settings_control_box(layout, stepped);
    const auto minus = core::settings_step_box(layout, value_box, false);
    const auto plus = core::settings_step_box(layout, value_box, true);
    expect(core::width_of(value_box) == 172 && core::height_of(value_box) == 30 &&
               minus.left == value_box.left + 2 && plus.right == value_box.right - 2 &&
               core::width_of(minus) == 28,
           "a stepper is 172 x 30 DIP with the minus and plus buttons at its ends");
    const auto summary = std::ranges::find(layout.items, core::SettingsItemKind::summary,
                                           &core::SettingsLayoutItem::kind);
    expect(layout.presets.at(0).left > summary->box.left &&
               layout.presets.at(2).right < summary->box.right &&
               layout.presets.at(0).bottom < summary->box.bottom &&
               layout.presets.at(1).left == layout.presets.at(0).right + 6,
           "the three preset buttons sit in a line inside the summary");
}

// 幅 700 DIP 未満の窓は全幅で、`:set` の名前を隠す印が立つ。
void verify_narrow()
{
    const auto rows = every_row();
    const auto narrow = laid(rows, core::LayoutRect{0, 40, 699, 772}, 0);
    expect(narrow.narrow && narrow.panel.left == 0 && core::width_of(narrow.border) == 0 &&
               narrow.search.left == 18,
           "a window under 700 DIP makes the panel full width without the border");
    const auto edge = laid(rows, core::LayoutRect{0, 40, 700, 772}, 0);
    expect(!edge.narrow && edge.panel.left == 240, "700 DIP still shows the drawer");
    const auto scaled = core::settings_layout(core::SettingsLayoutRequest{
        core::LayoutRect{0, 60, 1920, 1158}, 144, rows, short_widths, 0});
    expect(scaled.panel.left == 1920 - 690 && !scaled.narrow &&
               core::height_of(row_item(scaled, 0).box) == 84,
           "at 150% the drawer and the rows scale with the DPI");
}

// 札は右端を越えると次の段へ折り返し、行の領域がその分だけ下がる。
void verify_chip_wrap()
{
    const auto rows = every_row();
    const core::SettingsTextWidths wide{{120, 120, 120, 120, 120, 120}, {60, 60, 60}, 50, 40};
    const auto layout =
        core::settings_layout(core::SettingsLayoutRequest{wide_area, dpi, rows, wide, 0});
    expect(layout.chips.at(1).top == layout.chips.at(0).top &&
               layout.chips.at(2).top == layout.chips.at(0).top + 32 &&
               layout.chips.at(2).left == layout.chips.at(0).left &&
               layout.chips.at(4).top == layout.chips.at(0).top + 64,
           "chips wrap to the next line at the right edge");
    expect(layout.list.top == laid(rows, wide_area, 0).list.top + 64,
           "the list starts below the wrapped chips");
}

// 高さが足りなければ行の領域だけを送る。送りは 0 から上限へ切り詰める。
void verify_scroll()
{
    const auto rows = every_row();
    const core::LayoutRect small{0, 40, 1280, 440};
    const auto top = laid(rows, small, 0);
    expect(top.scroll_limit > 0 && top.scroll == 0 && laid(rows, wide_area, 0).scroll_limit >= 0,
           "a short window leaves rows below the list");
    const auto bottom = laid(rows, small, 100000);
    expect(bottom.scroll == top.scroll_limit && laid(rows, small, -5).scroll == 0 &&
               bottom.items.back().box.bottom + 16 == bottom.list.bottom &&
               bottom.search == top.search && bottom.close_button == top.close_button,
           "the scroll is clamped and only the list moves");
    const std::size_t last = rows.size() - 1;
    const auto revealed = core::settings_scroll_revealing(top, last);
    const auto shown = laid(rows, small, revealed);
    expect(revealed > 0 && row_item(shown, last).box.bottom <= shown.list.bottom &&
               row_item(shown, last).box.top >= shown.list.top,
           "revealing the last row scrolls just enough to show it");
    expect(core::settings_scroll_revealing(bottom, 0) == 0 &&
               core::settings_scroll_revealing(top, 0) == 0,
           "revealing the first row of a section also shows its heading");
    expect(core::settings_scroll_by(top, 0, 3) == 60 && core::settings_scroll_by(top, 0, -3) == 0 &&
               core::settings_scroll_by(bottom, bottom.scroll, 3) == bottom.scroll,
           "the wheel moves 20 DIP a line and stops at the ends");
    // 起点は渡した送り（描いた配置の送りではない）。描く前に 2 通来ても 1 通目の分が残る
    // （#1836 のレビュー R2）。
    const auto once = core::settings_scroll_by(top, top.scroll, 1);
    expect(once == 20 && core::settings_scroll_by(top, once, 1) == 40,
           "two wheel messages before a paint add up from the scroll they are given");
    expect(core::settings_paged_row(top, std::size_t{0}, true).value_or(0) > 0 &&
               core::settings_paged_row(top, last, true) == std::optional{last} &&
               core::settings_paged_row(top, std::size_t{0}, false) ==
                   std::optional<std::size_t>{0} &&
               core::settings_paged_row(top, std::nullopt, true) == std::optional<std::size_t>{0},
           "paging moves the focus by a list height and stops at the ends");
}

// 説明の欄（#2523）: 行の領域と下の帯の間に、3 行 ＋ 上下 10 DIP の高さで固定。左右は行の名前の左と
// 部品の右。欄を置いた後の行の領域が 3 行（168 DIP）に満たない窓では出さない。
void verify_description()
{
    const auto rows = every_row();
    const auto layout = laid(rows, wide_area, 0);
    const auto &first = row_item(layout, 0);
    expect(layout.description_line == core::LayoutRect{821, 644, 1280, 645} &&
               layout.description == core::LayoutRect{843, 655, 1258, 703} &&
               layout.description.left == first.box.left + 12 &&
               layout.description.right == core::settings_control_box(layout, first).right &&
               layout.footer_line.top == 713 && layout.list.bottom == layout.description_line.top,
           "the description sits between the list and the footer, three lines high");
    const auto none = laid({}, wide_area, 0);
    expect(none.description == layout.description && none.list == layout.list,
           "the description keeps its place when no row is visible");
    // 行の領域がちょうど 3 行ぶん残る高さが境。
    const auto edge = laid(rows, core::LayoutRect{0, 40, 1280, 477}, 0);
    const auto low = laid(rows, core::LayoutRect{0, 40, 1280, 476}, 0);
    expect(core::height_of(edge.list) == 168 && core::height_of(edge.description) == 48 &&
               low.description == core::LayoutRect{0, 0, 0, 0} &&
               low.description_line == core::LayoutRect{0, 0, 0, 0} &&
               low.list.bottom == low.footer_line.top && core::height_of(low.list) == 236,
           "a window that would leave less than three rows keeps the list without a description");
    const auto scaled = core::settings_layout(core::SettingsLayoutRequest{
        core::LayoutRect{0, 60, 1920, 1158}, 144, rows, short_widths, 0});
    expect(core::height_of(scaled.description) == 72 &&
               core::height_of(scaled.description_line) == core::height_of(scaled.footer_line),
           "the description scales with the DPI");
}

// 選んだ行は、欄のぶん低くなった行の領域に入る。欄の上は面の何も無い所で、下に隠れた行は当たらない。
void verify_description_reveal()
{
    const auto rows = every_row();
    const auto top = laid(rows, wide_area, 0);
    const auto inside = [&](std::size_t row)
    {
        const auto shown = laid(rows, wide_area, core::settings_scroll_revealing(top, row));
        const auto &box = row_item(shown, row).box;
        return box.top >= shown.list.top && box.bottom <= shown.description_line.top;
    };
    bool revealed = true;
    for (std::size_t row = 0; row < rows.size(); ++row)
    {
        revealed = revealed && inside(row);
    }
    expect(revealed, "every focused row is revealed above the description");
    const auto covered = std::ranges::any_of(top.items,
                                             [&](const core::SettingsLayoutItem &item)
                                             {
                                                 return item.kind == core::SettingsItemKind::row &&
                                                        item.box.top < top.footer_line.top &&
                                                        item.box.bottom > top.description_line.top;
                                             });
    const auto left = top.description.left + 20;
    bool quiet = true;
    for (auto y = top.description_line.top; y < top.footer_line.top; ++y)
    {
        quiet = quiet && core::settings_hit(top, left, y) ==
                             core::SettingsTarget{core::SettingsPart::panel, 0};
    }
    expect(covered && quiet, "a row under the description is not hit through it");
}

// 開いている間に配置が変わっても、見えていた焦点の行は見える所に残る（#2523）。低い窓から欄の
// 出る窓になったときと、窓を縮めたとき。ホイールで離れていた行へは戻さない。
void verify_scroll_kept()
{
    const auto rows = every_row();
    const core::LayoutRect low_area{0, 40, 1280, 476};
    const core::LayoutRect edge_area{0, 40, 1280, 477};
    const auto shown_after =
        [&rows](const core::SettingsLayout &before, const core::LayoutRect &area, std::size_t row)
    {
        const auto kept = core::settings_scroll_kept(before, laid(rows, area, before.scroll), row);
        const auto after = laid(rows, area, kept);
        const auto &box = row_item(after, row).box;
        return box.top >= after.list.top && box.bottom <= after.list.bottom;
    };
    bool kept = true;
    for (std::size_t row = 0; row < rows.size(); ++row)
    {
        const auto low = laid(rows, low_area, 0);
        const auto at_low = laid(rows, low_area, core::settings_scroll_revealing(low, row));
        const auto wide = laid(rows, wide_area, 0);
        const auto at_wide = laid(rows, wide_area, core::settings_scroll_revealing(wide, row));
        kept = kept && shown_after(at_low, edge_area, row) && shown_after(at_wide, edge_area, row);
    }
    expect(kept, "a visible focused row stays visible when the description appears or the window "
                 "shrinks");
    const auto away = laid(rows, low_area, 1000);
    const auto same = laid(rows, low_area, 0);
    expect(core::settings_scroll_kept(away, laid(rows, edge_area, 1000), 0) == 1000 &&
               core::settings_scroll_kept(same, laid(rows, edge_area, 0), std::nullopt) == 0 &&
               core::settings_scroll_kept(same, same, rows.size() - 1) == 0,
           "a row wheeled out of sight, no focus and an unchanged list keep the scroll");
}

// 寄せるのは、前の配置で全部見えていた行が、後の配置で外れるときだけ（#2523 のレビュー m2）。
// 見えかけの行・見出しだけ隠した行・外れない変化では、使う人が置いた送りを動かさない。
void verify_scroll_left_alone()
{
    const auto rows = every_row();
    const core::LayoutRect wider{0, 40, 1281, 772};
    const auto top = laid(rows, wide_area, 0);
    const auto first = static_cast<std::size_t>(
        std::ranges::find(rows, core::SettingsSection::editing, &core::SettingsLayoutRow::section) -
        rows.begin());
    const auto &box = row_item(top, first).box;
    const auto half = box.top - top.list.top + ((box.bottom - box.top) / 2);
    const auto kept_at = [&rows, first](const core::LayoutRect &area, std::int32_t scroll)
    {
        return core::settings_scroll_kept(laid(rows, wide_area, scroll), laid(rows, area, scroll),
                                          first);
    };
    expect(laid(rows, wide_area, half).scroll == half,
           "the first row of the editing section can be scrolled half out of the list");
    expect(kept_at(wider, half) == half,
           "a row half out of the list keeps the scroll when only the width changes");
    expect(kept_at(core::LayoutRect{0, 40, 1280, 700}, half) == half,
           "a row half out of the list keeps the scroll when the window shrinks");
    const auto headless = box.top - top.list.top;
    expect(core::settings_scroll_revealing(laid(rows, wide_area, headless), first) != headless &&
               kept_at(wider, headless) == headless,
           "the first row of a section keeps its hidden heading when only the width changes");
}

// 行の領域が同じなら、離れたのはホイールの送りなので戻さない。
void verify_scroll_same_list()
{
    const auto rows = every_row();
    const auto before = laid(rows, wide_area, 0);
    const auto wheeled = laid(rows, wide_area, 1000);
    expect(before.list == wheeled.list && core::settings_scroll_kept(before, wheeled, 0) == 1000,
           "wheeling the focused row away in an unchanged list keeps the scroll");
    const auto part = row_item(before, 0).box.top - before.list.top + 10;
    const auto nudged = laid(rows, wide_area, part);
    expect(row_item(nudged, 0).box.top < nudged.list.top &&
               core::settings_scroll_kept(before, nudged, 0) == part,
           "wheeling the focused row half out in an unchanged list keeps the scroll");
}

[[nodiscard]] bool wholly_seen(const core::SettingsLayout &layout, std::size_t row)
{
    const auto &box = row_item(layout, row).box;
    return box.top >= layout.list.top && box.bottom <= layout.list.bottom;
}

// 拡大率の違う画面へ移ると、送りは物理画素のままなので中身が大きくずれる（#2523 のレビュー n1）。
// その frame だけは、一部でも見えていた行を見える所へ寄せる。ホイールで離れていた行へは戻さない。
void verify_scroll_dpi_change()
{
    const auto rows = every_row();
    const auto laid_double = [&rows](std::int32_t scroll)
    {
        return core::settings_layout(core::SettingsLayoutRequest{
            core::LayoutRect{0, 80, 2560, 1544}, dpi * 2, rows, short_widths, scroll});
    };
    const auto first = static_cast<std::size_t>(
        std::ranges::find(rows, core::SettingsSection::editing, &core::SettingsLayoutRow::section) -
        rows.begin());
    const auto seen_after = [&](std::int32_t scroll)
    {
        const auto after = laid_double(scroll);
        const auto kept = core::settings_scroll_kept(laid(rows, wide_area, scroll), after, first);
        return !wholly_seen(after, first) && wholly_seen(laid_double(kept), first);
    };
    const auto top = laid(rows, wide_area, 0);
    const auto &box = row_item(top, first).box;
    const auto whole = box.top - top.list.top;
    const auto half = whole + ((box.bottom - box.top) / 2);
    expect(seen_after(whole), "a wholly visible row stays visible on a denser monitor");
    expect(seen_after(half), "a row half out of the list is revealed on a denser monitor");
    const auto dense = laid_double(0);
    const auto &dense_box = row_item(dense, first).box;
    const auto dense_half =
        dense_box.top - dense.list.top + ((dense_box.bottom - dense_box.top) / 2);
    const auto sparse = laid(rows, wide_area, dense_half);
    const auto back = core::settings_scroll_kept(laid_double(dense_half), sparse, first);
    expect(!wholly_seen(sparse, first) && wholly_seen(laid(rows, wide_area, back), first),
           "a row half out of the list is revealed on a less dense monitor");
    const auto away = whole + 400;
    expect(core::settings_scroll_kept(laid(rows, wide_area, away), laid_double(away), first) ==
               laid_double(away).scroll,
           "a row wheeled out of sight is not revealed by a DPI change");
}

// 行 1 つが入らない低い窓まで縮めて戻しても、選んだ行は全部見える（#2523 のレビュー m1）。低い間は
// 行の上端を行の領域の上端にそろえる。60 は行は入るが、最後の行の下の余白は入らない高さ。
void verify_scroll_round_trip()
{
    const auto rows = every_row();
    const core::LayoutRect low_area{0, 40, 1280, 476};
    const auto low_height = core::height_of(laid(rows, low_area, 0).list);
    for (const std::int32_t height : {0, 30, 60})
    {
        const core::LayoutRect tiny{0, 40, 1280, low_area.bottom - low_height + height};
        expect(core::height_of(laid(rows, tiny, 0).list) == height,
               "the tiny window leaves the list the asked height");
        bool back = true;
        for (std::size_t row = 0; row < rows.size(); ++row)
        {
            const auto from = laid(rows, wide_area,
                                   core::settings_scroll_revealing(laid(rows, wide_area, 0), row));
            const auto shrunk = laid(
                rows, tiny, core::settings_scroll_kept(from, laid(rows, tiny, from.scroll), row));
            const auto grown = laid(rows, wide_area, shrunk.scroll);
            const auto kept = core::settings_scroll_kept(shrunk, grown, row);
            back = back && wholly_seen(from, row) && wholly_seen(laid(rows, wide_area, kept), row);
        }
        expect(back, "the selected row is visible again after a window too low for one row");
    }
}

// 描いた後の答えは送りを置くが、使う人の操作ではない（#2523 のレビュー m1）。面を開いている間に
// 裏の合図で出た知らせも、開いている選ぶ欄の一覧も残る。面が閉じていれば何もしない。
void verify_scroll_settled()
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(app::OpenSettings{}));
    static_cast<void>(controller.apply(app::FocusSettingsRow{0}));
    static_cast<void>(controller.apply(app::OpenSettingsChoice{}));
    editing.nibrc().serve("set wrp\n");
    const auto noticed = controller.apply_frame(app::ReadNibrc{});
    const auto settled = controller.apply_frame(app::SettingsScrollSettled{120});
    expect(noticed.command_message.has_value() && settled.command_message.has_value(),
           "the settled scroll keeps the notice raised while the settings are open");
    expect(settled.settings_panel.has_value() && settled.settings_panel.value().scroll == 120 &&
               settled.settings_panel.value().choice.has_value(),
           "the settled scroll is placed and keeps the open choice list");
    const auto clamped = controller.apply_frame(app::SettingsScrollSettled{-5});
    expect(clamped.settings_panel.has_value() && clamped.settings_panel.value().scroll == 0,
           "a negative settled scroll is the top");
    static_cast<void>(controller.apply(app::CloseSettings{}));
    expect(!controller.apply_frame(app::SettingsScrollSettled{40}).settings_panel.has_value(),
           "the settled scroll does nothing after the panel closed");
}

// 当たりは描画と同じ矩形から引く。
void verify_hit()
{
    const auto rows = every_row();
    const auto layout = laid(rows, wide_area, 0);
    expect(core::settings_hit(layout, 400, 300).part == core::SettingsPart::outside &&
               core::settings_hit(layout, 825, 60).part == core::SettingsPart::panel &&
               hit_centre(layout, layout.close).part == core::SettingsPart::close &&
               hit_centre(layout, layout.search).part == core::SettingsPart::search &&
               hit_centre(layout, layout.chips.at(4)) ==
                   core::SettingsTarget{core::SettingsPart::chip, 4} &&
               hit_centre(layout, layout.revert).part == core::SettingsPart::revert &&
               hit_centre(layout, layout.close_button).part == core::SettingsPart::close_button,
           "the header, the chips and the footer buttons are hit by their boxes");
    // 組のボタンは行の領域に見えているときだけ当たる（機能の節の最初の行が見える所へ送る）。
    const auto featured =
        static_cast<std::size_t>(std::ranges::find(rows, core::SettingsSection::features,
                                                   &core::SettingsLayoutRow::section) -
                                 rows.begin());
    const auto shown = laid(rows, wide_area, core::settings_scroll_revealing(layout, featured));
    expect(hit_centre(layout, layout.presets.at(2)).part != core::SettingsPart::preset &&
               hit_centre(shown, shown.presets.at(2)) ==
                   core::SettingsTarget{core::SettingsPart::preset, 2},
           "a preset button is hit only while the summary is inside the list");
    const auto stepper = row_with(rows, core::SettingsControl::stepper);
    const auto &stepped = row_item(layout, stepper);
    const auto box = core::settings_control_box(layout, stepped);
    expect(hit_centre(layout, core::settings_step_box(layout, box, false)) ==
                   core::SettingsTarget{core::SettingsPart::row_minus, stepper} &&
               hit_centre(layout, core::settings_step_box(layout, box, true)) ==
                   core::SettingsTarget{core::SettingsPart::row_plus, stepper} &&
               hit_centre(layout, box) == core::SettingsTarget{core::SettingsPart::row, stepper},
           "a stepper is hit on its minus and plus buttons");
    const auto choice = row_with(rows, core::SettingsControl::choice);
    const auto &chosen = row_item(layout, choice);
    expect(hit_centre(layout, core::settings_control_box(layout, chosen)) ==
                   core::SettingsTarget{core::SettingsPart::row_value, choice} &&
               core::settings_hit(layout, chosen.box.left + 20, chosen.box.top + 20) ==
                   core::SettingsTarget{core::SettingsPart::row, choice},
           "a choice row is hit on its value box and on the row itself");
    // 上へ送られて見出しの行の下に隠れた行は当たらない。
    const core::LayoutRect small{0, 40, 1280, 440};
    const auto bottom = laid(rows, small, 100000);
    const auto &hidden = row_item(bottom, 0);
    expect(hidden.box.bottom <= bottom.list.top &&
               core::settings_hit(bottom, hidden.box.left + 20, hidden.box.top + 20).part !=
                   core::SettingsPart::row,
           "a row scrolled out of the list is not hit");
}

// 当たる行が無ければ 1 行の知らせだけ。「言語サーバー」の節の行（#1945）は表の行の後ろに見出しと
// 並び、「使う」「外す」は 72 × 28 のボタン・押す物の無い行は幅 0・畳みの行は 36 DIP。
void verify_empty_and_servers()
{
    const auto none = laid({}, wide_area, 0);
    expect(none.items.size() == 1 && none.items.front().kind == core::SettingsItemKind::empty &&
               none.scroll_limit == 0 && none.presets.at(0) == core::LayoutRect{0, 0, 0, 0},
           "no visible row leaves one line for the message");
    const auto rows = every_row();
    const auto headings = count_of(laid(rows, wide_area, 0), core::SettingsItemKind::heading);
    auto served_rows = rows;
    for (const auto control :
         {core::SettingsControl::action, core::SettingsControl::blank, core::SettingsControl::fold})
    {
        served_rows.push_back(
            core::SettingsLayoutRow{core::SettingsSection::language_server, control});
    }
    const auto served = laid(served_rows, wide_area, 0);
    const auto &heading = served.items.at(served.items.size() - 4);
    const auto &action = row_item(served, rows.size());
    const auto &blank = row_item(served, rows.size() + 1);
    const auto &fold = row_item(served, rows.size() + 2);
    const auto button = core::settings_control_box(served, action);
    expect(heading.kind == core::SettingsItemKind::heading &&
               heading.index == std::to_underlying(core::SettingsSection::language_server) &&
               count_of(served, core::SettingsItemKind::heading) == headings + 1 &&
               count_of(served, core::SettingsItemKind::row) == rows.size() + 3,
           "the language server rows follow their heading after the table rows");
    expect(core::width_of(button) == 72 && core::height_of(button) == 28 &&
               button.right == action.box.right - 12 &&
               core::width_of(core::settings_control_box(served, blank)) == 0 &&
               core::height_of(action.box) == 56 && core::height_of(fold.box) == 36,
           "Use and Remove are 72 x 28 DIP, a row without one has no box and the fold row is low");
    // 当たりは行の領域に見えているときだけなので、節が見える所まで送ってから引く。
    const auto at_end = laid(served_rows, wide_area, served.scroll_limit);
    const auto &shown_action = row_item(at_end, rows.size());
    expect(hit_centre(at_end, core::settings_control_box(at_end, shown_action)) ==
                   core::SettingsTarget{core::SettingsPart::row_value, rows.size()} &&
               core::settings_hit(at_end, shown_action.box.left + 20, shown_action.box.top + 20) ==
                   core::SettingsTarget{core::SettingsPart::row, rows.size()} &&
               hit_centre(at_end, row_item(at_end, rows.size() + 2).box) ==
                   core::SettingsTarget{core::SettingsPart::row, rows.size() + 2},
           "the button is hit on its box and the rest of the row only takes the focus");
    // 札と Ctrl+6 は節の見出しから終わりまでを見せる送りで着く。
    const core::LayoutRect small{0, 40, 1280, 440};
    const auto top = laid(served_rows, small, 0);
    const auto revealed =
        core::settings_scroll_revealing_section(top, core::SettingsSection::language_server);
    const auto shown = laid(served_rows, small, revealed);
    expect(revealed == top.scroll_limit && shown.items.back().box.bottom <= shown.list.bottom &&
               shown.items.at(shown.items.size() - 4).box.top >= shown.list.top,
           "a section is revealed from its heading to its last line");
}

// 要約の 1 行目が箱に入り切らなければ、箱は 1 行ぶん（17 DIP）高い（文を 2 行に折る）。
void verify_summary_height()
{
    const auto rows = every_row();
    auto long_widths = short_widths;
    long_widths.estimate = 392;
    const auto tall =
        core::settings_layout(core::SettingsLayoutRequest{wide_area, dpi, rows, long_widths, 0});
    long_widths.estimate = 391;
    const auto fitting =
        core::settings_layout(core::SettingsLayoutRequest{wide_area, dpi, rows, long_widths, 0});
    const auto summary_of = [](const core::SettingsLayout &layout)
    {
        return std::ranges::find(layout.items, core::SettingsItemKind::summary,
                                 &core::SettingsLayoutItem::kind)
            ->box;
    };
    expect(core::height_of(summary_of(tall)) == 113 && core::height_of(summary_of(fitting)) == 96 &&
               core::width_of(summary_of(tall)) == 391 + 24,
           "a summary line wider than its box makes the box one line taller");
}

[[nodiscard]] const app::SettingsView &panel_of(const app::EditorFrame &frame)
{
    static const app::SettingsView empty{};
    return frame.settings_panel.has_value() ? frame.settings_panel.value() : empty;
}

// 行の焦点と送りの意図。面は開いたままで、保存は閉じるときの 1 回だけ。本文は変わらない。
void verify_intents()
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(app::OpenSettings{}));
    const auto focused = controller.apply_frame(app::FocusSettingsRow{3});
    expect(panel_of(focused).focused == std::optional<std::size_t>{3},
           "FocusSettingsRow puts the focus on the visible row");
    const auto last = controller.apply_frame(app::FocusSettingsRow{1000});
    const auto &shown = panel_of(last);
    const std::size_t total =
        shown.rows.size() + shown.servers.size() + (shown.servers_hidden > 0 ? 1 : 0);
    expect(shown.focused == std::optional{total - 1},
           "a row past the end focuses the last row (the language server fold row)");
    const auto scrolled = controller.apply_frame(app::ScrollSettings{120});
    const auto clamped = controller.apply_frame(app::ScrollSettings{-4});
    expect(panel_of(scrolled).scroll == 120 && panel_of(clamped).scroll == 0 &&
               clamped.settings_panel.has_value() && editing.settings().writes() == 0,
           "ScrollSettings keeps the panel open and stores the scroll without writing");
    static_cast<void>(controller.apply(app::FocusSettingsRow{0}));
    static_cast<void>(controller.apply(app::ChangeSetting{true}));
    const auto closed = controller.apply_frame(app::CloseSettings{});
    expect(!closed.settings_panel.has_value() && editing.settings().writes() == 1 &&
               controller.text().size_bytes() == 0,
           "closing after a change writes once and the text is untouched");
    static_cast<void>(controller.apply(app::ScrollSettings{10}));
    static_cast<void>(controller.apply(app::FocusSettingsRow{1}));
    expect(!controller.settings_open() && editing.settings().writes() == 1,
           "the panel intents do nothing while the panel is closed");
}

// 操作「設定」は Ctrl+, で両方のモード。
void verify_operation()
{
    const core::KeyChord chord{true, false, core::OperationKey::comma};
    expect(core::operation_for(chord, core::EditMode::ordinary) ==
                   std::optional{core::EditorOperation::open_settings} &&
               core::operation_for(chord, core::EditMode::vim) ==
                   std::optional{core::EditorOperation::open_settings} &&
               core::key_chord_label(chord) == "Ctrl+," &&
               core::shown_chord(core::EditorOperation::open_settings, core::EditMode::vim)
                   .has_value(),
           "Ctrl+, opens the settings in both modes");
}
} // namespace

void verify_settings_panel_scope()
{
    verify_badge();
    verify_drawer();
    verify_controls();
    verify_narrow();
    verify_chip_wrap();
    verify_scroll();
    verify_description();
    verify_description_reveal();
    verify_scroll_kept();
    verify_scroll_left_alone();
    verify_scroll_same_list();
    verify_scroll_dpi_change();
    verify_scroll_round_trip();
    verify_scroll_settled();
    verify_hit();
    verify_empty_and_servers();
    verify_summary_height();
    verify_intents();
    verify_operation();
    verify_settings_choice_scope();
}
} // namespace nenenib::tests
