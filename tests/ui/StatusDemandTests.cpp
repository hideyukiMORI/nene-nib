// ステータスの文字組みの保持の枠（ADR 0079 の決定 11 と追補・ADR 0154 の決定 6・#776）。
// renderer が 1 frame で使う枠の数を status_layout_demand で数え、保持の配列の長さ
// status_layout_capacity と照らす。案内が出る frame で 11（診断の件数があれば 12・ADR 0161 の
// 決定 4）・録画中とキャレットの上の診断の文 8（件数があれば 9）・言語を畳んだ狭い窓で案内が
// 出るとしたら 10（最小の 360 DIP では案内は消えるので 6）。
#include "WindowChecks.hpp"

#include "BodyLayout.hpp"
#include "DevicePixels.hpp"
#include "DiagnosticCounts.hpp"
#include "DiagnosticsCount.hpp"
#include "EditorSettings.hpp"
#include "GuideContext.hpp"
#include "GuideRequest.hpp"
#include "OperationGuideLayout.hpp"
#include "StatusBarLayout.hpp"
#include "StatusGuideLayout.hpp"
#include "StatusLayoutDemand.hpp"
#include "StatusLeftInputs.hpp"
#include "StatusLeftState.hpp"
#include "StatusServerItem.hpp"

#include <cstddef>
#include <cstdint>
#include <variant>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
namespace win32 = nenenib::ui::win32;
using win32::StatusLeftState;

constexpr core::DiagnosticCounts no_counts{0, 0, core::DiagnosticsCount::complete};
constexpr core::DiagnosticCounts counted{2, 1, core::DiagnosticsCount::truncated};

[[nodiscard]] core::StatusBarLayout status_at(std::int32_t width_dips, std::uint32_t dpi,
                                              const core::DiagnosticCounts &counts)
{
    return core::status_bar_layout(core::to_pixels(width_dips, dpi), core::to_pixels(450, dpi), dpi,
                                   counts);
}

[[nodiscard]] std::size_t demand_in(const core::StatusBarLayout &status, std::uint32_t dpi,
                                    StatusLeftState left, core::GuideContext context)
{
    const auto body = core::body_layout(status.band.right, status.band.bottom, dpi,
                                        core::default_editor_settings().font_size);
    const auto guide =
        core::operation_guide_layout(core::GuideRequest{context, 0}, body, status, dpi);
    return win32::status_layout_demand(left, status, guide, false);
}

// showcmd の字がある frame（#2356）。字がある間は案内が引っ込む（application の guide_context）
// ので、案内の文脈は hidden で数える。
[[nodiscard]] std::size_t command_demand_at(std::int32_t width_dips, std::uint32_t dpi,
                                            StatusLeftState left,
                                            const core::DiagnosticCounts &counts)
{
    const auto status = status_at(width_dips, dpi, counts);
    const auto body = core::body_layout(status.band.right, status.band.bottom, dpi,
                                        core::default_editor_settings().font_size);
    const auto guide = core::operation_guide_layout(
        core::GuideRequest{core::GuideContext::hidden, 0}, body, status, dpi);
    return win32::status_layout_demand(left, status, guide, true);
}

// showcmd の 1 枠（#2356・D170 の (4)）。モードの frame で 8（件数で 9）、録画中と診断の文の frame
// で 10（件数を含む）。入力行と知らせの frame は書かない。どれも上限 12 に収まる。
void verify_command_demand()
{
    for (const std::uint32_t dpi : {96U, 120U, 144U})
    {
        expect(command_demand_at(900, dpi, StatusLeftState::mode, no_counts) == 8 &&
                   command_demand_at(900, dpi, StatusLeftState::mode, counted) == 9,
               "showcmd takes the guide's place: 8, or 9 with the count");
        expect(command_demand_at(900, dpi, StatusLeftState::recording, counted) == 10 &&
                   command_demand_at(900, dpi, StatusLeftState::diagnostic, counted) == 10,
               "recording or the diagnostic text with showcmd and the count use 10");
        expect(command_demand_at(900, dpi, StatusLeftState::message, counted) == 6 &&
                   command_demand_at(900, dpi, StatusLeftState::command_input, counted) == 5,
               "the notice and the input line do not write showcmd");
        for (const auto left :
             {StatusLeftState::mode, StatusLeftState::recording, StatusLeftState::diagnostic,
              StatusLeftState::message, StatusLeftState::command_input})
        {
            expect(command_demand_at(900, dpi, left, counted) <= win32::status_layout_capacity,
                   "showcmd never goes over the 12 retained layouts");
        }
    }
}

[[nodiscard]] std::size_t demand_at(std::int32_t width_dips, std::uint32_t dpi,
                                    StatusLeftState left, core::GuideContext context)
{
    return demand_in(status_at(width_dips, dpi, no_counts), dpi, left, context);
}

[[nodiscard]] std::size_t counted_demand_at(std::int32_t width_dips, std::uint32_t dpi,
                                            StatusLeftState left, core::GuideContext context)
{
    return demand_in(status_at(width_dips, dpi, counted), dpi, left, context);
}

// 左側の分かれ目（#2025）: 診断の文はトグルとモードを残す状態で、知らせと入力行は今までどおり
// 左側を全部使い、Ctrl+P の一覧が開いていればトグルの側へ落ちる。
void verify_status_left_order()
{
    using win32::StatusLeftInputs;
    expect(win32::status_left_of(StatusLeftInputs{.diagnostic = true}) ==
               StatusLeftState::diagnostic,
           "a diagnostic message keeps the toggle and the mode (ADR 0161 2026-11-24)");
    expect(win32::status_left_of(StatusLeftInputs{.message = true, .diagnostic = true}) ==
                   StatusLeftState::message &&
               win32::status_left_of(StatusLeftInputs{.command_line = true, .diagnostic = true}) ==
                   StatusLeftState::command_input,
           "a notice and the input line still take the whole left side over the diagnostic");
    expect(win32::status_left_of(StatusLeftInputs{.palette = true, .diagnostic = true}) ==
                   StatusLeftState::mode &&
               win32::status_left_of(StatusLeftInputs{.recording = true}) ==
                   StatusLeftState::recording &&
               win32::status_left_of(StatusLeftInputs{}) == StatusLeftState::mode,
           "the open list falls back to the toggle and recording keeps its own state");
}
} // namespace

void verify_status_demand()
{
    for (const std::uint32_t dpi : {96U, 120U, 144U})
    {
        const auto guided = demand_at(900, dpi, StatusLeftState::mode, core::GuideContext::other);
        expect(guided == 11, "a 900 DIP frame with the status guide uses 11 retained layouts");
        const auto most =
            counted_demand_at(900, dpi, StatusLeftState::mode, core::GuideContext::other);
        expect(most == 12 && most == win32::status_layout_capacity,
               "the diagnostic count adds the 12th retained layout (ADR 0161)");
        // 言語サーバーの進み具合は件数と同じ欄（ADR 0160 の 2026-11-22 の追補）。枠は増えない。
        const auto progress =
            core::status_bar_layout(core::to_pixels(900, dpi), core::to_pixels(450, dpi), dpi,
                                    core::StatusServerItem::server);
        const auto with_progress =
            demand_in(progress, dpi, StatusLeftState::mode, core::GuideContext::other);
        expect(with_progress <= win32::status_layout_capacity,
               "the language server progress uses the count's layout and adds none");
        expect(demand_at(900, dpi, StatusLeftState::recording, core::GuideContext::hidden) == 8 &&
                   counted_demand_at(900, dpi, StatusLeftState::recording,
                                     core::GuideContext::hidden) == 9,
               "recording hides the guide and uses 8, or 9 with the count");
        // キャレットの上の診断の文はトグルとモードの後ろに 1 枠（ADR 0161 の 2026-11-24 の追補・
        // #2025）。文を出す frame は案内を消し、録画とは排他なので最大は録画と同じ 9。
        expect(demand_at(900, dpi, StatusLeftState::diagnostic, core::GuideContext::hidden) == 8 &&
                   counted_demand_at(900, dpi, StatusLeftState::diagnostic,
                                     core::GuideContext::hidden) == 9,
               "the diagnostic message after the mode uses 8, or 9 with the count");
        expect(demand_at(900, dpi, StatusLeftState::message, core::GuideContext::hidden) == 5 &&
                   demand_at(900, dpi, StatusLeftState::command_input,
                             core::GuideContext::hidden) == 4,
               "the message uses 1 and the : input none besides the four items");
        expect(demand_at(360, dpi, StatusLeftState::mode, core::GuideContext::other) == 6,
               "the minimum window folds the language and drops the guide");
        const auto narrow =
            core::status_bar_layout(core::to_pixels(360, dpi), core::to_pixels(450, dpi), dpi);
        expect(win32::status_layout_demand(StatusLeftState::mode, narrow,
                                           core::OperationGuideLayout{core::StatusGuideLayout{}},
                                           false) == 10,
               "a folded status bar with the guide would use 10");
    }
    verify_status_left_order();
    verify_command_demand();
}
} // namespace nenenib::tests::ui
