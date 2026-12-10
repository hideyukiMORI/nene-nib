#pragma once

#include "PaneSide.hpp"
#include "SplitLayout.hpp"

namespace nenenib::core
{
// 操作中の枠の印（pane_emphasis）を決める入力（ADR 0148 の 2026-12-10 の追補・#2233）。
// layout と active は frame の同じ名前の欄。body_focused は本文に焦点が在るか（エクスプローラー・
// Ctrl+P の面・設定の面・入力行に焦点が在る間は偽）。other_preview はもう 1 つの枠がプレビューか、
// full_preview は全面のプレビューを見せているか。どの欄も単独で妥当な値なので公開 aggregate
// （CPP-003）。
struct PaneEmphasisRequest
{
    SplitLayout layout = SplitLayout::none;
    PaneSide active = PaneSide::first;
    bool body_focused = true;
    bool other_preview = false;
    bool full_preview = false;
};
} // namespace nenenib::core
