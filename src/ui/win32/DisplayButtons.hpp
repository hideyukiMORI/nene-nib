#pragma once

#include "DisplayForm.hpp"
#include "UiMessage.hpp"

#include <windows.h>

#include <array>
#include <utility>

namespace nenenib::ui::win32
{
// 「格子で表示しますか」の箱のボタン（ADR 0140 の 2026-12-30 の追補・D204）。並びの先頭が最初に
// 選ばれているボタン。id は道具（eng/window_driver.py の answer_question）が送る IDYES / IDNO。
// 文にアクセスキーの `&` を付けない（打っている途中の Y / N が答えにならない）。
using DisplayButton = std::pair<int, core::UiMessage>;
inline constexpr std::array<DisplayButton, 2> display_buttons{{
    {IDYES, core::UiMessage::dialog_giant_line_button_grid},
    {IDNO, core::UiMessage::dialog_giant_line_button_text},
}};

// 押されたボタンの id → 表示形式。箱を出せなかった 0 と知らない id は text。
[[nodiscard]] constexpr core::DisplayForm display_form_of(int button) noexcept
{
    return button == IDYES ? core::DisplayForm::grid : core::DisplayForm::text;
}
} // namespace nenenib::ui::win32
