#pragma once

#include "OpeningStep.hpp"

#include <array>
#include <utility>

namespace nenenib::ui::win32
{
// 窓を作り終える道の、最初の frame（start_rendering）の後の列（ADR 0206 の決定 3・#2373）。
// `.nibrc` の読みは先頭で、モーダルの箱（中で窓メッセージを回す段）より前に置く。起動の途中に
// 打った鍵は OS の列に残り、窓のループか箱の中で初めて取られるので、必ず `.nibrc` の後に流れる。
// 最初の frame が frame の待ちで飛ばされた起動（start_rendering は描かずに成功を返す）でも同じ列を
// 流すので、読みは FirstFramePresented（ループの中の後の描画まで遅れ得る）に結ばない。
inline constexpr std::array opening_steps{
    OpeningStep::read_nibrc,  OpeningStep::update_title, OpeningStep::announce,
    OpeningStep::ask_display, OpeningStep::start_timers, OpeningStep::post_autosave_question};

// 段の中でモーダルの箱が窓メッセージ（打った鍵）を回し得るか。
[[nodiscard]] constexpr bool opening_step_pumps_messages(OpeningStep step) noexcept
{
    switch (step)
    {
    case OpeningStep::announce:
    case OpeningStep::ask_display:
        return true;
    case OpeningStep::read_nibrc:
    case OpeningStep::update_title:
    case OpeningStep::start_timers:
    case OpeningStep::post_autosave_question:
        return false;
    }
    std::unreachable();
}

// 列を受けて順に段を呼ぶ唯一の口。EditorWindow::initialize が段の写しを渡し、試験は替え玉で呼ばれた
// 段を数える。
template <typename Runner> constexpr void run_opening_steps(const Runner &run)
{
    for (const OpeningStep step : opening_steps)
    {
        run(step);
    }
}
} // namespace nenenib::ui::win32
