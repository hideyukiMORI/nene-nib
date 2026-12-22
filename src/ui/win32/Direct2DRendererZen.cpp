// Zen の形と描き方（ADR 0208 の決定 4〜6）。配置は core の Zen の関数（zen_body・zen_title_bar・
// zen_status_bar）と ui の zen_panes の 1 本で、窓の行数と当たりが同じ値を引く。帯とステータス
// バーと行番号の地とエクスプローラーとミニマップは描かない（frame の explorer と minimap は値なし・
// application が隠す）。下の 1 行はステータスの保持の枠を 1 つだけ使う（上限 12 の内）。
#include "Direct2DRenderer.hpp"

#include "CommandLayout.hpp"
#include "DiagnosticCounts.hpp"
#include "EditMode.hpp"
#include "EditorFrame.hpp"
#include "ExplorerLayout.hpp"
#include "MinimapLayout.hpp"
#include "OperationGuideLayout.hpp"
#include "PanelFormat.hpp"
#include "PanelTextFormats.hpp"
#include "StatusBarLayout.hpp"
#include "StatusLayoutDemand.hpp"
#include "StatusLeftState.hpp"
#include "TitleBarLayout.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "ZenColumn.hpp"
#include "ZenLayout.hpp"
#include "ZenMode.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace nenenib::ui::win32
{
namespace
{
// 下の 1 行の項目の間（ASCII の空白・CNF-016 は日本語の空白も拒む）。
constexpr std::string_view zen_line_gap = "    ";

// 3 桁ごとに `,` で区切った数（選ばれた絵の「2,184 字」）。
[[nodiscard]] std::string grouped(std::size_t value)
{
    std::string digits = std::to_string(value);
    for (auto at = digits.size(); at > 3; at -= 3)
    {
        digits.insert(at - 3, 1, ',');
    }
    return digits;
}

// モード（Vim のときだけ）・行・字数・録画中のマクロを並べた 1 行（決定 6・9）。
[[nodiscard]] std::string zen_line_text(const application::EditorFrame &frame)
{
    std::string text;
    if (frame.mode == core::EditMode::vim)
    {
        text.append(frame.mode_label);
        text.append(zen_line_gap);
    }
    text.append(core::ui_text_filled(core::UiMessage::status_zen_line, frame.language,
                                     {std::to_string(frame.caret.position.line.value)}));
    // 字数は行の右（決定 9・選ばれた絵の「5 行目　2,184 字」）。1 MiB を超える本文では値が無い。
    if (frame.zen_characters.has_value())
    {
        text.append(zen_line_gap);
        text.append(core::ui_text_filled(core::UiMessage::status_zen_characters, frame.language,
                                         {grouped(frame.zen_characters.value())}));
    }
    if (frame.recording.has_value())
    {
        text.append(zen_line_gap);
        text.append("recording @");
        text.push_back(frame.recording.value());
    }
    return text;
}
} // namespace

// Zen は入口のここで分かれる（ADR 0208 の決定 5・普通の形の計算は変えない）。
WindowShape Direct2DRenderer::window_shape(const application::EditorFrame &frame)
{
    if (frame.zen == core::ZenMode::on)
    {
        const auto size = context_->GetSize();
        return zen_shape(frame, static_cast<std::int32_t>(size.width),
                         static_cast<std::int32_t>(size.height));
    }
    return chrome_shape(frame);
}

void Direct2DRenderer::draw_window(const application::EditorFrame &frame, const WindowShape &shape)
{
    if (frame.zen == core::ZenMode::on)
    {
        draw_zen_window(frame, shape);
        return;
    }
    draw_chrome(frame, shape);
}

WindowShape Direct2DRenderer::zen_shape(const application::EditorFrame &frame, std::int32_t width,
                                        std::int32_t height)
{
    const core::LayoutRect client{0, 0, width, height};
    const auto panes = zen_panes(body_text_, frame.settings, client, dpi_);
    const auto body = panes.first;
    const auto item =
        core::status_server_item(frame.diagnostic_counts, frame.language_server_served);
    const auto line =
        core::zen_status_bar(core::status_bar_layout(width, height, dpi_, item), body, dpi_);
    // 本文の案内だけを残す（ステータスの案内は描かない・決定 6）。
    auto guide = core::operation_guide_layout(guide_request(frame), body, line, dpi_);
    if (std::holds_alternative<core::StatusGuideLayout>(guide))
    {
        guide = std::monostate{};
    }
    return WindowShape{width,
                       height,
                       core::zen_title_bar(core::title_bar_layout(
                           application::title_bar_input(frame, width, dpi_))),
                       line,
                       core::explorer_layout(client, dpi_, std::nullopt),
                       core::minimap_layout(client, dpi_, frame.settings.font_size, false),
                       panes,
                       body,
                       guide};
}

void Direct2DRenderer::draw_zen_window(const application::EditorFrame &frame,
                                       const WindowShape &shape)
{
    // 帯・ステータスバー・余白は本文の地のまま（決定 6）。
    fill(core::LayoutRect{0, 0, shape.width, shape.height}, frame.palette.background);
    // 全面プレビュー（Markdown のプレビューだけの面）も同じ 80 桁の列（zen_body）に描く。
    draw_body_area(frame, shape.body.band, shape.panes, shape.guide);
    draw_zen_line(frame, shape.status);
}

void Direct2DRenderer::draw_zen_line(const application::EditorFrame &frame,
                                     const core::StatusBarLayout &line)
{
    status_layout_cursor_ = 0;
    switch (status_left_state(frame))
    {
    case StatusLeftState::command_input:
        // 入力行（`:` `/`）と補完の面は今の描き方で、1 行の左右に置く（ZenCommand の絵）。
        fill_rounded(line.band, frame.palette.status, static_cast<float>(line.corner_radius));
        draw_command(frame, core::command_input_label(core::command_layout(line, dpi_, 0), dpi_));
        draw_completions(frame, line);
        return;
    case StatusLeftState::message:
        // 知らせ（保存した・失敗した・検索の当たり）は 1 行の真ん中。帯より長い文は書式が末尾を
        // `…` にして切る（#2358）。
        // 守り: panels_drawn と組（作るのは描く前の panel_formats_ready・#2370 の 2 本目）。
        if (frame.command_message.has_value() && panel_formats_drawable(formats_, PanelFormat::zen))
        {
            write_status(frame.command_message.value().text(), formats_.zen_line.Get(), line.band,
                         frame.palette.text);
        }
        return;
    case StatusLeftState::mode:
    case StatusLeftState::recording:
    case StatusLeftState::diagnostic:
        break;
    }
    // 守り: panels_drawn と組（作るのは描く前の panel_formats_ready・#2370 の 2 本目）。
    if (!panel_formats_drawable(formats_, PanelFormat::zen))
    {
        return;
    }
    write_status(zen_line_text(frame), formats_.zen_line.Get(), line.band, frame.palette.muted);
}
} // namespace nenenib::ui::win32
