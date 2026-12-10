// 分割したときの操作中の枠の印（ADR 0148 の 2026-12-10 の追補・#2233）。core の純関数
// pane_emphasis の全部の組（分割の形 × 操作中の側 × 本文の焦点 × もう 1 つの枠がプレビューか ×
// 全面のプレビュー）と、線の矩形 pane_line_rect の太さ（DPI で丸めて最低 1・帯より高くしない）。
// scope `--split-resize` が呼ぶ。
#include "BodyFocusFacts.hpp"
#include "LayoutRect.hpp"
#include "PaneEmphasis.hpp"
#include "PaneEmphasisRequest.hpp"
#include "PaneSide.hpp"
#include "Scopes.hpp"
#include "SplitLayout.hpp"
#include "TestSupport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::tests
{
namespace
{
constexpr std::array<core::SplitLayout, 3> layouts{
    core::SplitLayout::none, core::SplitLayout::vertical, core::SplitLayout::horizontal};
constexpr std::array<core::PaneSide, 2> sides{core::PaneSide::first, core::PaneSide::second};
constexpr std::array<bool, 2> flags{false, true};

[[nodiscard]] core::PaneSide opposite(core::PaneSide side) noexcept
{
    switch (side)
    {
    case core::PaneSide::first:
        return core::PaneSide::second;
    case core::PaneSide::second:
        return core::PaneSide::first;
    }
    std::unreachable();
}

// 期待値を組から直接書く（実装の分岐を写さない形で、決定 1〜3 の文のとおり）。
[[nodiscard]] bool expected(const core::PaneEmphasisRequest &request,
                            const core::PaneEmphasis &emphasis)
{
    const bool split = request.layout != core::SplitLayout::none && !request.full_preview;
    const auto line = split && request.body_focused ? std::optional{request.active} : std::nullopt;
    const auto veil =
        split && !request.other_preview ? std::optional{opposite(request.active)} : std::nullopt;
    const std::uint8_t alpha = veil.has_value() ? core::pane_veil_alpha : 0;
    return emphasis.line == line && emphasis.veil == veil && emphasis.veil_alpha == alpha;
}

// 組の通し番号 index（0〜47）を 5 つの欄に読み替える（入れ子のループを避ける・関数の深さの上限）。
[[nodiscard]] core::PaneEmphasisRequest request_at(std::size_t index) noexcept
{
    return core::PaneEmphasisRequest{layouts.at(index / 16), sides.at((index / 8) % 2),
                                     flags.at((index / 4) % 2), flags.at((index / 2) % 2),
                                     flags.at(index % 2)};
}

void verify_every_combination()
{
    constexpr std::size_t combinations = 48;
    std::size_t checked = 0;
    for (std::size_t index = 0; index < combinations; ++index)
    {
        const auto request = request_at(index);
        expect(expected(request, core::pane_emphasis(request)),
               "pane_emphasis follows decisions 1 to 3 for every combination");
        ++checked;
    }
    expect(checked == 48, "the combinations are 3 layouts x 2 sides x 2 x 2 x 2");
}

void verify_named_cases()
{
    const auto single = core::pane_emphasis(core::PaneEmphasisRequest{});
    expect(!single.line.has_value() && !single.veil.has_value() && single.veil_alpha == 0,
           "a single pane draws nothing");
    const auto left = core::pane_emphasis(core::PaneEmphasisRequest{
        core::SplitLayout::vertical, core::PaneSide::first, true, false, false});
    expect(left.line == std::optional{core::PaneSide::first} &&
               left.veil == std::optional{core::PaneSide::second} && left.veil_alpha == 64,
           "the left pane gets the line and the right pane a veil of 64 / 255");
    const auto panel = core::pane_emphasis(core::PaneEmphasisRequest{
        core::SplitLayout::horizontal, core::PaneSide::second, false, false, false});
    expect(!panel.line.has_value() && panel.veil == std::optional{core::PaneSide::first},
           "a focused panel hides the line and keeps the veil");
    const auto preview = core::pane_emphasis(core::PaneEmphasisRequest{
        core::SplitLayout::vertical, core::PaneSide::first, true, true, false});
    expect(preview.line == std::optional{core::PaneSide::first} && !preview.veil.has_value(),
           "a preview pane is never veiled");
    const auto full = core::pane_emphasis(core::PaneEmphasisRequest{
        core::SplitLayout::vertical, core::PaneSide::first, true, false, true});
    expect(!full.line.has_value() && !full.veil.has_value(),
           "the full preview draws neither the line nor the veil");
}

void verify_line_rect()
{
    const core::LayoutRect band{10, 40, 600, 400};
    expect(core::pane_line_rect(band, 96) == core::LayoutRect{10, 40, 600, 42},
           "the line is 2 pixels at 96 DPI on the top edge of the band");
    expect(core::pane_line_rect(band, 144) == core::LayoutRect{10, 40, 600, 43},
           "the line is 3 pixels at 144 DPI");
    expect(core::pane_line_rect(band, 192) == core::LayoutRect{10, 40, 600, 44},
           "the line is 4 pixels at 192 DPI");
    expect(core::pane_line_rect(band, 20) == core::LayoutRect{10, 40, 600, 41},
           "the line keeps at least one pixel");
    expect(core::pane_line_rect(core::LayoutRect{0, 5, 100, 6}, 192) ==
               core::LayoutRect{0, 5, 100, 6},
           "the line never grows past the band");
}

// 焦点を取る面の欄の数（決定 2）。面を足して BodyFocusFacts に欄が増えたら、ここが落ちる。下の 16
// の 組と面の名指しを増やしてから数を直す。
static_assert(sizeof(core::BodyFocusFacts) == 4,
              "a new focus taker needs its own case in verify_body_focus");

void verify_body_focus()
{
    constexpr std::size_t combinations = 16;
    std::size_t focused = 0;
    for (std::size_t index = 0; index < combinations; ++index)
    {
        const core::BodyFocusFacts facts{(index & 1U) != 0, (index & 2U) != 0, (index & 4U) != 0,
                                         (index & 8U) != 0};
        focused += core::body_holds_focus(facts) ? 1U : 0U;
    }
    expect(focused == 1 && core::body_holds_focus(core::BodyFocusFacts{}),
           "the body holds the focus only while nothing else is open");
    expect(!core::body_holds_focus(core::BodyFocusFacts{true, false, false, false}) &&
               !core::body_holds_focus(core::BodyFocusFacts{false, true, false, false}) &&
               !core::body_holds_focus(core::BodyFocusFacts{false, false, true, false}) &&
               !core::body_holds_focus(core::BodyFocusFacts{false, false, false, true}),
           "the input line, a focused explorer, Ctrl+P and the settings each take the focus");
}
} // namespace

void verify_pane_emphasis_contracts()
{
    verify_every_combination();
    verify_named_cases();
    verify_line_rect();
    verify_body_focus();
}
} // namespace nenenib::tests
