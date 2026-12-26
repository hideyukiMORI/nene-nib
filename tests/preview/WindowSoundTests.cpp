// #2505: 本窓 EditorWindow と打鍵の音のつなぎ（ADR 0211 の決定
// 4）。本窓を作り、窓の手続きへ通知を直に 送って、frame
// の後に鳴らす行（sound_after_frame）と押し続けの印を置く行（hold_pressed_key）が
// あることを替え玉の音の port で見る。
// 本窓は作るとき必ず見せる（ShowWindow）ので、使う人の画面に出ない別の desktop に作る。スレッドを
// その desktop
// に移せなければ窓を作らずに失敗する。画面の切り替え（SwitchDesktop）・本物のキー入力・
// クリップボードは使わない。音は出さない（port は替え玉）。
#include "DeviceWarmup.hpp"
#include "EditorSettings.hpp"
#include "EditorWindow.hpp"
#include "Milestone.hpp"
#include "ScrollProbeEditing.hpp"
#include "TimingPort.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSounds.hpp"
#include "Win32IdleWatch.hpp"
#include "Win32MotionClock.hpp"
#include "Win32WslDistributions.hpp"
#include "WindowFailure.hpp"

#include <windows.h>

#include <objbase.h>

#include <cstddef>
#include <cstdio>
#include <optional>
#include <vector>

namespace
{
namespace core = nenenib::core;
namespace ui = nenenib::ui::win32;
namespace adapters = nenenib::adapters::win32;
using nenenib::tests::preview::ScrollProbeEditing;

// OS が WM_KEYDOWN に載せる形: 回数 1・走査符号・押す前の状態（bit 30）。
constexpr LPARAM pressed = 0x001E0001;
constexpr LPARAM repeated = 0x401E0001;

// 画面に出た frame を数える（時計は読まない）。
class PresentedFrames final : public nenenib::application::TimingPort
{
  public:
    void mark(core::Milestone milestone) noexcept override
    {
        count_ += milestone == core::Milestone::frame_presented ? 1U : 0U;
    }
    [[nodiscard]] std::size_t count() const noexcept
    {
        return count_;
    }

  private:
    std::size_t count_ = 0;
};

[[nodiscard]] std::size_t expect(bool condition, const char *message)
{
    if (condition)
    {
        return 0;
    }
    std::fprintf(stderr, "FAIL: %s\n", message);
    return 1;
}

// 呼んだスレッドを、画面に出ない新しい desktop に移す。窓も COM も作る前に呼ぶ。desktop は process
// の 終わりに OS が片付ける（窓を作ったスレッドは離れられない）。
[[nodiscard]] bool leave_the_visible_desktop() noexcept
{
    const HDESK hidden =
        CreateDesktopW(L"NeNeNibWindowSoundTests", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    return hidden != nullptr && SetThreadDesktop(hidden) != FALSE &&
           GetThreadDesktop(GetCurrentThreadId()) == hidden;
}

// 1 枚描かせる。frame の待ちが立たずに飛ばした分は頼み直す（ADR 0133）。
[[nodiscard]] bool paint(HWND window, const PresentedFrames &frames)
{
    const std::size_t before = frames.count();
    for (int attempt = 0; attempt < 8 && frames.count() == before; ++attempt)
    {
        static_cast<void>(SendMessageW(window, WM_PAINT, 0, 0));
    }
    return frames.count() != before;
}

// キーを 1 つ窓の手続きへ直に送り、1 枚描かせて、鳴った音を数える。描けなければ値なし。
[[nodiscard]] std::optional<std::size_t>
sounds_of_key(HWND window, LPARAM state, ScrollProbeEditing &editing, const PresentedFrames &frames)
{
    static_cast<void>(SendMessageW(window, WM_KEYDOWN, WPARAM{'A'}, state));
    static_cast<void>(SendMessageW(window, WM_CHAR, WPARAM{'a'}, state));
    if (!editing.typing_sound().take_played().empty() || !paint(window, frames))
    {
        return std::nullopt;
    }
    return editing.typing_sound().take_played().size();
}

// 押し続けの通知を列に積んで受け取り、音が鳴るまで続ける。窓が通知の時刻（GetMessageTime）を渡して
// いなければ 50 ms がたたず、鳴らないまま CTest の TIMEOUT で落ちる（時計は読まない）。
// 鳴れば真、描けないか積めなければ偽。
[[nodiscard]] bool sounds_while_held(HWND window, ScrollProbeEditing &editing,
                                     const PresentedFrames &frames)
{
    for (;;)
    {
        MSG message{};
        if (PostMessageW(window, WM_KEYDOWN, WPARAM{'A'}, repeated) == FALSE ||
            PeekMessageW(&message, window, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE) == FALSE)
        {
            return false;
        }
        DispatchMessageW(&message);
        static_cast<void>(SendMessageW(window, WM_CHAR, WPARAM{'a'}, repeated));
        if (!paint(window, frames))
        {
            return false;
        }
        if (!editing.typing_sound().take_played().empty())
        {
            return true;
        }
    }
}

// CTest が Skipped と数える終了コード（CMakeLists.txt の SKIP_RETURN_CODE と同じ値）。
constexpr int not_measured = 77;

// 本窓を作れなかった理由を分ける。描けない機械だけが環境（値なし）で、class の登録と窓の作成の
// 失敗は欠陥。
[[nodiscard]] std::optional<std::size_t> without_window(ui::WindowFailure failure)
{
    switch (failure)
    {
    case ui::WindowFailure::render:
        std::printf("not measured (environment): the editor window cannot draw here\n");
        return std::nullopt;
    case ui::WindowFailure::class_registration:
        return expect(false, "the editor window class is registered");
    case ui::WindowFailure::creation:
        return expect(false, "the editor window is created");
    }
    return expect(false, "the window failure is a known one");
}

// 落ちた数。環境で測れなければ値なし。
[[nodiscard]] std::optional<std::size_t> verify_window()
{
    ScrollProbeEditing editing(std::optional<core::EditorSettings>{
        core::typewriter_switched(core::default_editor_settings(), true)});
    PresentedFrames frames;
    adapters::Win32WslDistributions wsl(adapters::wsl_lxss_key);
    adapters::Win32MotionClock motion;
    adapters::Win32IdleWatch idle;
    ui::DeviceWarmup warmup;
    warmup.make(false);
    const auto window = ui::EditorWindow::create(
        GetModuleHandleW(nullptr), editing.controller(), {frames, wsl, motion, idle},
        {editing.layouts(), warmup, editing.controller().display_language(), std::nullopt});
    if (!window)
    {
        return without_window(window.error());
    }
    const HWND handle = window.value()->handle();
    std::size_t failures = 0;
    failures += expect(paint(handle, frames), "the editor window presents a frame");
    failures +=
        expect(editing.typing_sound().prepared() == std::vector{core::TypingSoundKind::portable} &&
                   editing.typing_sound().take_played().empty(),
               "the first frame prepares the sound and plays nothing");
    failures += expect(sounds_of_key(handle, pressed, editing, frames) == std::optional{1U},
                       "a pressed key sounds once, after the window presents its frame");
    failures += expect(sounds_of_key(handle, repeated, editing, frames) == std::optional{0U},
                       "a repeat at the same time is silent: the window marks it before the key");
    failures += expect(sounds_of_key(handle, pressed, editing, frames) == std::optional{1U},
                       "the next press sounds again");
    failures += expect(editing.controller().text().text() == "aaa", "every key reached the text");
    failures += expect(sounds_while_held(handle, editing, frames),
                       "a held key sounds again: the window hands over the time of the message");
    return failures;
}
} // namespace

int main()
{
    if (!leave_the_visible_desktop())
    {
        std::fprintf(stderr, "FAIL: the test cannot leave the visible desktop\n");
        return 1;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
    {
        std::fprintf(stderr, "FAIL: COM is not initialized\n");
        return 1;
    }
    const std::optional<std::size_t> failures = verify_window();
    CoUninitialize();
    if (!failures.has_value())
    {
        return not_measured;
    }
    std::printf("Window sound: %zu failures\n", failures.value());
    return failures.value() == 0 ? 0 : 1;
}
