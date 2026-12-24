#include "WindowChecks.hpp"
#include "WindowTimer.hpp"

#include <utility>

namespace nenenib::tests::ui
{
// 窓のタイマーの番号の写し（ADR 0137 の決定 1）。WM_TIMER の autosave の番号は自動退避の合図だけに
// 写り、選択の番号とも窓が張っていない番号とも混ざらない。窓は作らない（実機の WM_TIMER は
// eng/verify-window.py --autosave が送る）。
void verify_window_timers()
{
    using nenenib::ui::win32::window_timer_of;
    using nenenib::ui::win32::WindowTimer;
    constexpr WPARAM autosave = std::to_underlying(WindowTimer::autosave);
    constexpr WPARAM selection = std::to_underlying(WindowTimer::selection);
    expect(autosave != selection, "the autosave timer has its own number");
    expect(window_timer_of(autosave) == WindowTimer::autosave,
           "WM_TIMER with the autosave number is the autosave tick");
    expect(window_timer_of(selection) == WindowTimer::selection,
           "WM_TIMER with the selection number keeps scrolling the selection");
    constexpr WPARAM preview = std::to_underlying(WindowTimer::preview);
    expect(preview != autosave && preview != selection, "the preview timer has its own number");
    expect(window_timer_of(preview) == WindowTimer::preview,
           "WM_TIMER with the preview number is the preview tick");
    constexpr WPARAM language_server = std::to_underlying(WindowTimer::language_server);
    expect(language_server != autosave && language_server != selection &&
               language_server != preview,
           "the language server timer has its own number");
    expect(window_timer_of(language_server) == WindowTimer::language_server,
           "WM_TIMER with the language server number is the language server tick");
    constexpr WPARAM key_map = std::to_underlying(WindowTimer::key_map);
    expect(key_map != preview && key_map != autosave && key_map != selection &&
               key_map != language_server && window_timer_of(key_map) == WindowTimer::key_map,
           "WM_TIMER with the key map number is the map timeout");
    expect(nenenib::ui::win32::key_map_timeout_milliseconds == 1'000,
           "the map wait is one second (ADR 0176 decision 4)");
    constexpr WPARAM tab_tip = std::to_underlying(WindowTimer::tab_tip);
    expect(tab_tip != key_map && tab_tip != preview && tab_tip != autosave &&
               tab_tip != selection && tab_tip != language_server &&
               window_timer_of(tab_tip) == WindowTimer::tab_tip,
           "WM_TIMER with the tab tip number is the tab tip tick (#1789)");
    expect(nenenib::ui::win32::default_tab_tip_milliseconds == 400,
           "the tab tip waits the Windows default of 400 ms when the setting is unreadable");
    expect(!window_timer_of(0).has_value() && !window_timer_of(13).has_value() &&
               window_timer_of(7) == WindowTimer::caret_motion &&
               window_timer_of(8) == WindowTimer::settings_choice &&
               window_timer_of(9) == WindowTimer::idle_play &&
               window_timer_of(10) == WindowTimer::completion_note &&
               window_timer_of(11) == WindowTimer::tab_drag &&
               window_timer_of(12) == WindowTimer::nibrc_check,
           "a number the window never set is ignored");
    expect(nenenib::ui::win32::tab_drag_edge_milliseconds == 150,
           "a dragged tab held past the end of an overflowing band moves one place every 150 ms");
    expect(nenenib::ui::win32::nibrc_check_settle_milliseconds == 300,
           "a .nibrc tab is checked again 300 ms after its text last changed (#2443)");
    expect(nenenib::ui::win32::completion_note_settle_milliseconds == 100,
           "the completion note waits 100 ms after the chosen row last moved (#2347)");
    expect(nenenib::ui::win32::language_server_interval_milliseconds == 30'000,
           "the language server tick comes every 30 seconds (ADR 0160)");
    expect(nenenib::ui::win32::preview_interval_milliseconds == 200,
           "the preview tick comes every 200 ms (ADR 0155)");
    expect(nenenib::ui::win32::autosave_interval_milliseconds == 30'000,
           "the autosave tick comes every 30 seconds (D47)");
}
} // namespace nenenib::tests::ui
