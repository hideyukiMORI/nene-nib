#pragma once

#include "Milestone.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nenenib::ui::win32
{
// 普通の最初の frame に出ない面の書式の群（#2370 の 2 本目・ADR 0132 の 2026-12-22 の追補）。
// 書式は箱 TextFormatBox に入り、その面を最初に描く frame で箱の口 panel_formats_ready が作る。
// - project_search: 全文検索の当たりの行の 2 段と入力欄の右の進み具合（3 つ・本文の字体を含む）。
// - preview: 探して見る面のプレビュー欄（4 つ・本文の字体を含む）。
// - tips: タブ・hover・引数の情報の札（1 つ）。
// - zen: Zen の下の 1 行（1 つ）。
// - tree: エクスプローラーの面の太字（1 つ。細字は起動画面の行と共用なので起動で作る）。
enum class PanelFormat : std::uint8_t
{
    project_search,
    preview,
    tips,
    zen,
    tree
};

inline constexpr std::array<PanelFormat, 5> every_panel_format{
    PanelFormat::project_search, PanelFormat::preview, PanelFormat::tips, PanelFormat::zen,
    PanelFormat::tree};

// 群ごとに、その frame がその面を描くか（位置は panel_slot）。
using PanelsDrawn = std::array<bool, every_panel_format.size()>;

[[nodiscard]] constexpr std::size_t panel_slot(PanelFormat panel) noexcept
{
    return std::to_underlying(panel);
}

// 群を作り終えた節目。直前の panel_formats_started からの区間が、その面の書式を作った時間。
[[nodiscard]] constexpr core::Milestone panel_milestone(PanelFormat panel) noexcept
{
    switch (panel)
    {
    case PanelFormat::project_search:
        return core::Milestone::project_search_formats_created;
    case PanelFormat::preview:
        return core::Milestone::preview_formats_created;
    case PanelFormat::tips:
        return core::Milestone::tip_formats_created;
    case PanelFormat::zen:
        return core::Milestone::zen_formats_created;
    case PanelFormat::tree:
        return core::Milestone::tree_formats_created;
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
