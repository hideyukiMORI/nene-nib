#pragma once

#include "KeyPress.hpp"

#include <cstdint>
#include <windows.h>

namespace nenenib::ui::win32
{
// 押しっぱなしの自動の繰り返しか（WM_KEYDOWN の lParam の前の状態のビット）。
[[nodiscard]] constexpr application::KeyPress key_press_of(WPARAM word, LPARAM data) noexcept
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) == 0)
    {
        return application::KeyPress::first;
    }
    return word == VK_ESCAPE ? application::KeyPress::repeated_escape
                             : application::KeyPress::repeated;
}

// WM_KEYDOWN の頭で、鍵を送る前に毎回置く。押し続けの Esc は Zen を出る数に入れず（ADR 0208 の
// 決定 7）、押し続けの鍵はタイプライターの音を間引く（ADR 0211 の決定 4）。
// message_time はその通知の時刻（GetMessageTime）。
// 処理が遅れても打った時の間隔のままで、処理の遅れに揺れない。
template <typename Controller>
void hold_pressed_key(Controller &controller, WPARAM word, LPARAM data, LONG message_time) noexcept
{
    controller.hold_key(key_press_of(word, data), static_cast<std::uint32_t>(message_time));
}
} // namespace nenenib::ui::win32
