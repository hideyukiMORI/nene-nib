#include "DisplayQuestionBox.hpp"

#include "DisplayButtons.hpp"
#include "EditorWindowDetail.hpp"

#include <commctrl.h>

#include <array>
#include <bit>
#include <string_view>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
// 探している文字と、見つけたボタン。
using LabelledButton = std::pair<std::wstring_view, HWND>;

BOOL CALLBACK match_label(HWND child, LPARAM data) noexcept
{
    auto &wanted = *std::bit_cast<LabelledButton *>(data);
    std::array<wchar_t, 64> text{};
    const int length = GetWindowTextW(child, text.data(), static_cast<int>(text.size()));
    if (std::wstring_view(text.data(), static_cast<std::size_t>(length)) != wanted.first)
    {
        return TRUE;
    }
    wanted.second = child;
    return FALSE;
}

void enable_buttons(HWND box, bool enabled) noexcept
{
    for (const auto &button : display_buttons)
    {
        SendMessageW(box, TDM_ENABLE_BUTTON, static_cast<WPARAM>(button.first),
                     enabled ? TRUE : FALSE);
    }
}

// 全部のボタンが無効だった箱には focus が無い。戻さないと Space が効かず、選ばれているボタンも
// 見えない。「次の部品へ」では 2 つ目に当たるので、文字で名指しする。
void focus_button(HWND box, std::wstring_view label) noexcept
{
    LabelledButton wanted{label, nullptr};
    EnumChildWindows(box, match_label, std::bit_cast<LPARAM>(&wanted));
    if (wanted.second != nullptr)
    {
        SendMessageW(box, WM_NEXTDLGCTL, std::bit_cast<WPARAM>(wanted.second), TRUE);
    }
}
} // namespace

// SDK-ABI: TASKDIALOGCONFIG::pfCallback
// NOLINTNEXTLINE(readability-function-size)
HRESULT CALLBACK DisplayQuestionBox::pfCallback(HWND box, UINT event, WPARAM word, LPARAM /*data*/,
                                                LONG_PTR context) noexcept
{
    std::bit_cast<DisplayQuestionBox *>(context)->notified(box, event, word);
    return S_OK;
}

void DisplayQuestionBox::notified(HWND box, UINT event, WPARAM word) noexcept
{
    if (event == TDN_CREATED)
    {
        enable_buttons(box, false);
        return;
    }
    if (event != TDN_TIMER || opened_ ||
        !answers_open(word, detail::held(VK_RETURN) || detail::held(VK_SPACE)))
    {
        return;
    }
    opened_ = true;
    enable_buttons(box, true);
    focus_button(box, first_label_);
}
} // namespace nenenib::ui::win32
