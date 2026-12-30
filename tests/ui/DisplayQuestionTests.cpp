// 「格子で表示しますか」の箱（#2553・D204・ADR 0140 の 2026-12-30 の追補）。本物の箱は出さず、
// 箱の合図を同じ順で送って、ボタンの代わりの子窓が押せるかを読む。経過は引数で渡し、時計を読まない。
#include "DisplayButtons.hpp"
#include "DisplayForm.hpp"
#include "DisplayLanguage.hpp"
#include "DisplayQuestionBox.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <commctrl.h>

#include <algorithm>
#include <array>
#include <bit>

namespace nenenib::tests::ui
{
namespace
{
using nenenib::ui::win32::answer_delay_milliseconds;
using nenenib::ui::win32::answers_open;
using nenenib::ui::win32::display_buttons;
using nenenib::ui::win32::display_form_of;
using nenenib::ui::win32::DisplayQuestionBox;

constexpr const wchar_t *grid_label = L"grid";

// TaskDialog の代わり。ボタンの有効・無効を子窓へ写し、focus の頼みの相手を覚える。
LRESULT CALLBACK box_procedure(HWND window, UINT message, WPARAM word, LPARAM data) noexcept
{
    if (message == TDM_ENABLE_BUTTON)
    {
        EnableWindow(GetDlgItem(window, static_cast<int>(word)), data != 0 ? TRUE : FALSE);
        return 0;
    }
    if (message == WM_NEXTDLGCTL)
    {
        SetWindowLongPtrW(window, GWLP_USERDATA, std::bit_cast<LONG_PTR>(word));
        return 0;
    }
    return DefWindowProcW(window, message, word, data);
}

void add_button(HWND box, const wchar_t *label, int id)
{
    const HWND button =
        CreateWindowExW(0, L"STATIC", label, WS_CHILD, 0, 0, 0, 0, box, nullptr, nullptr, nullptr);
    SetWindowLongPtrW(button, GWLP_ID, id);
}

// 「そのまま」を先に作る（先頭の子ではなく文字で選ぶ事を見る）。
[[nodiscard]] HWND scripted_box()
{
    const HWND box =
        CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    SetWindowLongPtrW(box, GWLP_WNDPROC, std::bit_cast<LONG_PTR>(&box_procedure));
    add_button(box, L"text", IDNO);
    add_button(box, grid_label, IDYES);
    return box;
}

[[nodiscard]] bool pressable(HWND box, int id)
{
    return IsWindowEnabled(GetDlgItem(box, id)) != FALSE;
}

[[nodiscard]] bool closed_to_answers(HWND box)
{
    return !pressable(box, IDYES) && !pressable(box, IDNO);
}

[[nodiscard]] bool focused(HWND box, int id)
{
    return GetWindowLongPtrW(box, GWLP_USERDATA) == std::bit_cast<LONG_PTR>(GetDlgItem(box, id));
}

void notify(DisplayQuestionBox &question, HWND box, UINT event, WPARAM word)
{
    expect(DisplayQuestionBox::pfCallback(box, event, word, 0,
                                          std::bit_cast<LONG_PTR>(&question)) == S_OK,
           "the box goes on after every notification");
}

// この試験のスレッドのキーの状態だけを書き換える（本物のキーは押さない）。
void hold_key(int key, bool down)
{
    std::array<BYTE, 256> keys{};
    keys.at(static_cast<std::size_t>(key)) = down ? BYTE{0x80} : BYTE{0};
    expect(SetKeyboardState(keys.data()) != FALSE, "the key state of this thread is set");
}

void verify_display_buttons()
{
    expect(display_buttons.front().first == IDYES && display_buttons.back().first == IDNO,
           "the grid button is first (the default) and the text button second");
    expect(display_form_of(IDYES) == core::DisplayForm::grid &&
               display_form_of(IDNO) == core::DisplayForm::text &&
               display_form_of(0) == core::DisplayForm::text &&
               display_form_of(IDCANCEL) == core::DisplayForm::text,
           "only the grid button answers grid; a box that failed answers text");
    using enum core::DisplayLanguage;
    for (const core::DisplayLanguage language : {japanese, english, simplified_chinese})
    {
        expect(
            std::ranges::none_of(display_buttons, [language](const auto &button)
                                 { return core::ui_text(button.second, language).contains('&'); }),
            "no button has an access key, so one letter never answers");
    }
    expect(core::ui_text(display_buttons.front().second, japanese) == "格子で表示する" &&
               core::ui_text(display_buttons.back().second, japanese) == "そのまま表示する",
           "the buttons say what they do (D204)");
}

void verify_answer_delay()
{
    expect(!answers_open(0, false) && !answers_open(answer_delay_milliseconds - 1, false) &&
               answers_open(answer_delay_milliseconds, false),
           "answers open once the delay has passed");
    expect(!answers_open(answer_delay_milliseconds * 100, true),
           "a held answer key keeps the answers closed however long it is held");
}

void verify_box_opens_late()
{
    hold_key(VK_RETURN, false);
    const HWND box = scripted_box();
    DisplayQuestionBox question(grid_label);
    notify(question, box, TDN_CREATED, 0);
    expect(closed_to_answers(box), "both buttons are disabled when the box appears");
    notify(question, box, TDN_TIMER, answer_delay_milliseconds - 1);
    expect(closed_to_answers(box) && GetWindowLongPtrW(box, GWLP_USERDATA) == 0,
           "they stay disabled until the delay has passed");
    notify(question, box, TDN_TIMER, answer_delay_milliseconds);
    expect(pressable(box, IDYES) && pressable(box, IDNO), "then both can be pressed");
    expect(focused(box, IDYES), "the focus goes to the grid button");
    SetWindowLongPtrW(box, GWLP_USERDATA, 0);
    notify(question, box, TDN_TIMER, answer_delay_milliseconds * 2);
    expect(GetWindowLongPtrW(box, GWLP_USERDATA) == 0,
           "later ticks do not take the focus back from the chosen button");
    DestroyWindow(box);
}

void verify_held_key_keeps_closed(int key)
{
    hold_key(key, true);
    if (GetKeyState(key) >= 0)
    {
        // 使う人の入力の desktop でない所では、OS は Space などの状態を答えない（実測
        // 2026-12-30）。
        unmeasured("the held key of the display question: no key state on this desktop");
        return;
    }
    const HWND box = scripted_box();
    DisplayQuestionBox question(grid_label);
    notify(question, box, TDN_CREATED, 0);
    notify(question, box, TDN_TIMER, answer_delay_milliseconds);
    notify(question, box, TDN_TIMER, answer_delay_milliseconds * 10);
    expect(closed_to_answers(box), "a held Enter or Space keeps the buttons disabled");
    hold_key(key, false);
    notify(question, box, TDN_TIMER, answer_delay_milliseconds * 11);
    expect(pressable(box, IDYES) && pressable(box, IDNO) && focused(box, IDYES),
           "releasing it opens the answers");
    DestroyWindow(box);
}
} // namespace

void verify_display_question()
{
    verify_display_buttons();
    verify_answer_delay();
    verify_box_opens_late();
    verify_held_key_keeps_closed(VK_RETURN);
    verify_held_key_keeps_closed(VK_SPACE);
}
} // namespace nenenib::tests::ui
