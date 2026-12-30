#include "AskDisplayForm.hpp"

#include "DisplayButtons.hpp"
#include "DisplayQuestionBox.hpp"
#include "UiMessage.hpp"
#include "WideUiText.hpp"

#include <commctrl.h>

#include <array>
#include <bit>
#include <string>

namespace nenenib::ui::win32
{
namespace
{
// IDI_QUESTION（MAKEINTRESOURCEW(32514)）を C の cast を書かずに作る（CPP-009）。
[[nodiscard]] HICON question_icon() noexcept
{
    return LoadIconW(nullptr, std::bit_cast<PCWSTR>(static_cast<ULONG_PTR>(32514)));
}
} // namespace

core::DisplayForm ask_display_form(HWND owner, const wchar_t *title, core::DisplayLanguage language)
{
    const std::wstring question =
        wide_ui_text(core::UiMessage::dialog_giant_line_question, language);
    const std::array<std::wstring, 2> labels{wide_ui_text(display_buttons[0].second, language),
                                             wide_ui_text(display_buttons[1].second, language)};
    const std::array<TASKDIALOG_BUTTON, 2> rows{{{display_buttons[0].first, labels[0].c_str()},
                                                 {display_buttons[1].first, labels[1].c_str()}}};
    DisplayQuestionBox box(labels[0]);
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    config.hwndParent = owner;
    config.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_USE_HICON_MAIN | TDF_CALLBACK_TIMER;
    config.pszWindowTitle = title;
    config.hMainIcon = question_icon();
    config.pszContent = question.c_str();
    config.cButtons = static_cast<UINT>(rows.size());
    config.pButtons = rows.data();
    config.nDefaultButton = display_buttons.front().first;
    config.pfCallback = &DisplayQuestionBox::pfCallback;
    config.lpCallbackData = std::bit_cast<LONG_PTR>(&box);
    int pressed = 0;
    const HRESULT shown = TaskDialogIndirect(&config, &pressed, nullptr, nullptr);
    return display_form_of(SUCCEEDED(shown) ? pressed : 0);
}
} // namespace nenenib::ui::win32
