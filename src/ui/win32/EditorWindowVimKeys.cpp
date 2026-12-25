// Vim のモードの鍵の問いの面（ADR 0210・#2476）の鍵・マウス・IME の写し。何をするかは
// VimKeysInput の純関数と controller が決め、ここは窓のメッセージを渡すだけ。面はモーダルなので、
// 開いている間はマウスもホイールも右の押しも本文へ渡さない。
#include "EditorWindow.hpp"

#include "EditorWindowDetail.hpp"
#include "ScrollVimKeys.hpp"
#include "SettingsKeyPress.hpp"
#include "VimKeysInput.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysPanel.hpp"
#include "WheelTurn.hpp"

#include <cstddef>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
// 「1 画面ずつ」のホイールの設定のときの 1 刻みの行数。
constexpr std::size_t page_wheel_lines = 5;
} // namespace

using detail::held;
using detail::high_word_of;
using detail::low_word_of;

void EditorWindow::press_vim_keys_key(WPARAM word, LPARAM data)
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    const auto &question = controller_.vim_keys_question();
    if (!question.has_value())
    {
        return;
    }
    const SettingsKeyPress press{word, held(VK_CONTROL), held(VK_SHIFT),
                                 (data & repeated_key_bit) != 0};
    const auto intent = vim_keys_intent(press, question.value(), drawn_vim_keys_layout());
    if (intent.has_value())
    {
        send(intent.value());
    }
}

// 鍵は全部受ける。Alt と組んだ鍵（Alt+F4 など）は OS の既定処理へ渡す。
bool EditorWindow::take_vim_keys_key(UINT message, WPARAM word, LPARAM data)
{
    if (!controller_.vim_keys_question_open())
    {
        return false;
    }
    switch (message)
    {
    case WM_KEYDOWN:
        press_vim_keys_key(word, data);
        return true;
    case WM_CHAR:
        return true;
    default:
        return false;
    }
}

// 最後に描いた面の配置（まだ描いていなければ値なし）。
std::optional<core::VimKeysLayout> EditorWindow::drawn_vim_keys_layout() const
{
    return renderer_ == nullptr ? std::nullopt : renderer_->vim_keys_layout();
}

core::VimKeysPart EditorWindow::vim_keys_part_under(LPARAM data) const
{
    const auto layout = drawn_vim_keys_layout();
    return layout.has_value()
               ? core::vim_keys_hit(layout.value(), low_word_of(data), high_word_of(data))
               : core::VimKeysPart::outside;
}

bool EditorWindow::press_vim_keys(LPARAM data)
{
    if (!controller_.vim_keys_question_open())
    {
        return false;
    }
    vim_keys_pressed_ = vim_keys_part_under(data);
    return true;
}

bool EditorWindow::release_vim_keys(LPARAM data)
{
    const auto pressed = std::exchange(vim_keys_pressed_, std::nullopt);
    if (!controller_.vim_keys_question_open())
    {
        return false;
    }
    if (pressed.has_value())
    {
        const auto intent = vim_keys_release_intent(pressed.value(), vim_keys_part_under(data));
        if (intent.has_value())
        {
            send(intent.value());
        }
        return true;
    }
    // 面を開いた押し（ステータスの「Vim」）の離し。面の部品は動かさず、今までの片付けへ流す。
    return false;
}

bool EditorWindow::wheel_vim_keys(std::int32_t delta)
{
    const auto &question = controller_.vim_keys_question();
    if (!question.has_value())
    {
        vim_keys_wheel_remainder_ = 0;
        return false;
    }
    const auto layout = drawn_vim_keys_layout();
    if (!layout.has_value())
    {
        return true;
    }
    const auto turn = wheel_turned(vim_keys_wheel_remainder_, delta,
                                   wheel_lines_per_notch(wheel_setting_, page_wheel_lines));
    vim_keys_wheel_remainder_ = turn.remainder;
    const auto from = question.value().scroll;
    const auto top = core::vim_keys_scrolled(layout.value(), from, turn.lines);
    if (top != from)
    {
        send(application::ScrollVimKeys{top});
    }
    return true;
}
} // namespace nenenib::ui::win32
