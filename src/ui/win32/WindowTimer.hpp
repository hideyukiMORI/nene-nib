#pragma once

#include "CompletionNoteTimer.hpp"
#include "IdlePlay.hpp"
#include "IdlePlayTimer.hpp"
#include "MapTimer.hpp"
#include "RepaintCause.hpp"
#include "TabTipTimer.hpp"

#include <windows.h>

#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
// 窓が張るタイマーの閉じた集合。値は SetTimer の番号で、WM_TIMER の wParam に返る。selection は
// 画面外への選択を続ける 50 ms（押している間だけ）、autosave は自動退避の合図（ADR 0137 の決定 1・
// 窓の作成から壊れるまで）、preview は Markdown のプレビューの解析を頼む合図（ADR 0155・frame に
// プレビューがある間だけ）、language_server は言語サーバーの古さの合図（ADR 0160 の決定 6・窓の
// 作成から壊れるまで）、key_map は Vim の `map` の待ち（ADR 0176 の決定 4・左辺の途中で
// 鍵を積んだ間だけの 1 回）、tab_tip はタブの札の待ち（#1789・タブに載せた間だけの 1 回）、
// caret_motion はキャレットの動きの合図（ADR 0192 の決定 3・動いている間だけ）、settings_choice は
// 設定の選ぶ欄の一覧の頭文字の 1 秒（#1926・一覧へ字を送るたびに張り直す 1 回）、idle_play は
// 起動画面の放置の合図（ADR 0203 の決定 1・数える場面の間だけの 30 秒おき）、completion_note は
// 補完の面で選んでいる行の落ち着きの待ち（#2347・選んでいる行が変わるたびに張り直す 1 回）、
// tab_drag はタブのドラッグの間に点があふれた帯の端の外にあるときの送り（ADR 0056 の 2026-12-22
// の追補・その間だけ）、nibrc_check は `.nibrc` のタブの検査の落ち着きの待ち（#2443・本文を変える
// たびに張り直す 1 回）。増えたら下の switch が落ちる（CPP-002）。
enum class WindowTimer : UINT_PTR
{
    selection = 1,
    autosave = 2,
    preview = 3,
    language_server = 4,
    key_map = 5,
    tab_tip = 6,
    caret_motion = 7,
    settings_choice = 8,
    idle_play = 9,
    completion_note = 10,
    tab_drag = 11,
    nibrc_check = 12,
};

// 自動退避の合図の間隔（D47 の 30 秒）。時刻は読まず、OS のタイマーに数えさせる。
inline constexpr UINT autosave_interval_milliseconds = 30'000;

// プレビューの合図の間隔（ADR 0155 の決定 8 の 200 ms）。時刻は読まず、OS のタイマーに数えさせる。
inline constexpr UINT preview_interval_milliseconds = 200;

// 言語サーバーの古さの合図の間隔（ADR 0160 の決定 6 の 30 秒）。時刻は読まず、OS のタイマーに
// 数えさせる。
inline constexpr UINT language_server_interval_milliseconds = 30'000;

// `map` の待ちの長さ（ADR 0176 の決定 4 の 1 秒・Vim の timeoutlen の既定）。時刻は読まず、OS の
// タイマーに数えさせる。
inline constexpr UINT key_map_timeout_milliseconds = 1'000;

// 選ぶ欄の一覧の頭文字の跳びで、打った字を忘れるまでの間（#1926・採用案の 1 秒）。時刻は読まず、
// OS のタイマーに数えさせる。
inline constexpr UINT settings_choice_typing_milliseconds = 1'000;

// タブの札の待ち（#1789）の既定。OS の載せの待ち時間（SPI_GETMOUSEHOVERTIME）が読めないときの
// Windows の既定の 400 ms。
inline constexpr UINT default_tab_tip_milliseconds = 400;

// 補完の面で選んでいる行の落ち着きの待ち（#2347・ADR 0200 の 2026-12-17 の追補の 100 ms）。
// 矢印を押し続ける間（鍵の繰り返しは約 33 ms おき）は張り直しが続いて切れない。時刻は読まず、OS の
// タイマーに数えさせる。
inline constexpr UINT completion_note_settle_milliseconds = 100;

// `.nibrc` のタブの検査の落ち着きの待ち（#2443・ADR 0206 の 2026-12-23 の追補 3）。打ち続ける間は
// 張り直しが続いて切れない。時刻は読まず、OS のタイマーに数えさせる。
inline constexpr UINT nibrc_check_settle_milliseconds = 300;

// タブのドラッグで点があふれた帯の端の外にある間、掴んだタブを 1 つずつ動かして帯を送る間隔（ADR
// 0056 の 2026-12-22 の追補の決定 3）。時刻は読まず、OS のタイマーに数えさせる。
inline constexpr UINT tab_drag_edge_milliseconds = 150;

// キャレットの動きの合図の間隔（ADR 0192 の決定 3）。OS のタイマーの最小（USER_TIMER_MINIMUM）の
// 10 ms。経過は合図の間隔で数えず、時計の port で測る。
inline constexpr UINT caret_motion_interval_milliseconds = 10;

// 起動画面の放置の合図の間隔（ADR 0203 の決定 1 の 30 秒）。時刻は読まず、OS
// のタイマーに数えさせる。
inline constexpr UINT idle_play_interval_milliseconds = core::idle_play_tick_seconds * 1'000U;

// 動きの合図のタイマーを張っておくか（ADR 0192 の決定 3・ADR 0203 の決定 6）。キャレットの動き・
// 火花・起動画面の遊びの演出のどれかを描いている間だけ。演出は戻りが終わって frame に載らなくなった
// ら外れる。
[[nodiscard]] constexpr bool caret_motion_wanted(bool moving, bool sparking,
                                                 bool idle_play_shown) noexcept
{
    return moving || sparking || idle_play_shown;
}

// 演出の今の回の番号と frame の番号の組（#2205）。
using IdlePlayStep = std::pair<std::uint32_t, std::uint32_t>;

// 動きの合図を送るか（#2205）。キャレットの動きか火花が生きている間は毎回送る（経過の ms で四隅と
// 粒を進める）。演出だけを運ぶ間は、今の回と frame の番号が前に送った合図と同じなら送らない。絵は
// 種と frame の番号の純関数で、controller の覚えも経過を frame の番号でしか読まない（ADR 0203 の
// 決定 3・4）ので、送って描き直しても画素は同じになる。タイマーは約 15.6 ms（OS が刻みを細かく
// していれば 10 ms）おき、frame は 60 Hz なので、送らない合図は 1 秒に 4〜40 回。
[[nodiscard]] constexpr bool caret_motion_tick_wanted(bool moving, bool sparking,
                                                      std::optional<IdlePlayStep> sent,
                                                      std::optional<IdlePlayStep> now) noexcept
{
    return moving || sparking || !now.has_value() || sent != now;
}

// この描き直しを窓の絵の写しの上に描いてよいか（ADR 0203 の 2026-12-09 の追補の決定 2・#2205）。
// 描き直しを起こしたのが動きの合図だけで、キャレットの動きも粒も生きておらず、frame に演出が在る
// ときだけ。frame の中身は比べない（合図が演出のほかに frame の何も変えないことは application の
// 試験 `nib_tests --idle-play` が縛る）。
[[nodiscard]] constexpr bool frame_backdrop_wanted(RepaintCause cause, bool moving, bool sparking,
                                                   bool idle_play_shown) noexcept
{
    switch (cause)
    {
    case RepaintCause::motion_signal:
        return !moving && !sparking && idle_play_shown;
    case RepaintCause::other:
        return false;
    }
    std::unreachable();
}

// WM_TIMER の wParam を窓のタイマーへ写す。窓が張っていない番号は値なし。
[[nodiscard]] constexpr std::optional<WindowTimer> window_timer_of(WPARAM id) noexcept
{
    const auto timer = static_cast<WindowTimer>(id);
    switch (timer)
    {
    case WindowTimer::selection:
    case WindowTimer::autosave:
    case WindowTimer::preview:
    case WindowTimer::language_server:
    case WindowTimer::key_map:
    case WindowTimer::tab_tip:
    case WindowTimer::caret_motion:
    case WindowTimer::settings_choice:
    case WindowTimer::idle_play:
    case WindowTimer::completion_note:
    case WindowTimer::tab_drag:
    case WindowTimer::nibrc_check:
        return timer;
    }
    return std::nullopt;
}

// controller が頼んだ `map` の待ちのタイマーを張る・外す（決定 4）。start は張り直しで 1 秒を
// 数え直す。頼みが無ければ何もしない。
inline void follow_key_map_timer(HWND window, std::optional<application::MapTimer> request) noexcept
{
    if (!request.has_value())
    {
        return;
    }
    switch (request.value())
    {
    case application::MapTimer::start:
        static_cast<void>(SetTimer(window, std::to_underlying(WindowTimer::key_map),
                                   key_map_timeout_milliseconds, nullptr));
        return;
    case application::MapTimer::stop:
        static_cast<void>(KillTimer(window, std::to_underlying(WindowTimer::key_map)));
        return;
    }
}

// controller が頼んだタブの札の待ちのタイマーを張る・外す（#1789）。start は張り直しで待ちを
// 数え直す。待ちの長さは窓が起動と WM_SETTINGCHANGE で読んだ OS の載せの待ち時間。頼みが無ければ
// 何もしない。
inline void follow_tab_tip_timer(HWND window, std::optional<application::TabTipTimer> request,
                                 UINT milliseconds) noexcept
{
    if (!request.has_value())
    {
        return;
    }
    switch (request.value())
    {
    case application::TabTipTimer::start:
        static_cast<void>(
            SetTimer(window, std::to_underlying(WindowTimer::tab_tip), milliseconds, nullptr));
        return;
    case application::TabTipTimer::stop:
        static_cast<void>(KillTimer(window, std::to_underlying(WindowTimer::tab_tip)));
        return;
    }
}

// controller が頼んだ起動画面の放置の合図のタイマーを張る・外す（ADR 0203 の決定 1）。start は
// 30 秒おきに張る、stop は外す。頼みが無ければ何もしない。
inline void follow_idle_play_timer(HWND window,
                                   std::optional<application::IdlePlayTimer> request) noexcept
{
    if (!request.has_value())
    {
        return;
    }
    switch (request.value())
    {
    case application::IdlePlayTimer::start:
        static_cast<void>(SetTimer(window, std::to_underlying(WindowTimer::idle_play),
                                   idle_play_interval_milliseconds, nullptr));
        return;
    case application::IdlePlayTimer::stop:
        static_cast<void>(KillTimer(window, std::to_underlying(WindowTimer::idle_play)));
        return;
    }
}
// controller が頼んだ補完の説明の落ち着きの待ちのタイマーを張る・外す（#2347）。start は張り直しで
// 待ちを数え直す。頼みが無ければ何もしない。
inline void
follow_completion_note_timer(HWND window,
                             std::optional<application::CompletionNoteTimer> request) noexcept
{
    if (!request.has_value())
    {
        return;
    }
    switch (request.value())
    {
    case application::CompletionNoteTimer::start:
        static_cast<void>(SetTimer(window, std::to_underlying(WindowTimer::completion_note),
                                   completion_note_settle_milliseconds, nullptr));
        return;
    case application::CompletionNoteTimer::stop:
        static_cast<void>(KillTimer(window, std::to_underlying(WindowTimer::completion_note)));
        return;
    }
}

// controller が頼んだ `.nibrc` のタブの検査の落ち着きの待ちを張り直す（#2443）。頼みが無ければ何も
// しない（張ったタイマーは切れて合図を 1 回送る）。
inline void follow_nibrc_check_timer(HWND window, bool requested) noexcept
{
    if (requested)
    {
        static_cast<void>(SetTimer(window, std::to_underlying(WindowTimer::nibrc_check),
                                   nibrc_check_settle_milliseconds, nullptr));
    }
}
} // namespace nenenib::ui::win32
