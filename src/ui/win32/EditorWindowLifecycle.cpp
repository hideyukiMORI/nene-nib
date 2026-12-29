#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "AppIconResource.hpp"
#include "ClosingConfirm.hpp"
#include "ClosingSteps.hpp"
#include "EditorSettings.hpp"
#include "EndSession.hpp"
#include "ExitCause.hpp"
#include "ExitPlan.hpp"
#include "FirstFramePresented.hpp"
#include "FrameSounds.hpp"
#include "LayoutRect.hpp"
#include "Milestone.hpp"
#include "OpeningSteps.hpp"
#include "PointerPress.hpp"
#include "PreviewScrollSettled.hpp"
#include "ReadNibrc.hpp"
#include "RenderFault.hpp"
#include "RenderNext.hpp"
#include "RenderStep.hpp"
#include "RgbColor.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarWidth.hpp"
#include "UiMessage.hpp"
#include "UnsavedTab.hpp"
#include "WideUiText.hpp"
#include "WindowBackdrop.hpp"
#include "WindowCorners.hpp"
#include "WindowFit.hpp"
#include "WindowPlacementCalls.hpp"

#include <dwmapi.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::ui::win32
{
using detail::font_of;
using detail::widen;

namespace
{
constexpr wchar_t class_name[] = L"NeNeNib.Editor";

// DWM の COLORREF は 0x00BBGGRR（#795・ADR 0008 の決定 9 の追記）。
[[nodiscard]] constexpr COLORREF colorref_of(core::RgbColor color) noexcept
{
    constexpr unsigned green_shift = 8U;
    constexpr unsigned blue_shift = 16U;
    return static_cast<COLORREF>(color.red) | (static_cast<COLORREF>(color.green) << green_shift) |
           (static_cast<COLORREF>(color.blue) << blue_shift);
}

constexpr wchar_t title_suffix[] = L" - NeNe Nib";

// 描画の失敗の種類を application の分け方へ写す（ADR 0133 の 2026-12-15 の追補）。
[[nodiscard]] constexpr application::RenderFault render_fault_of(RenderFailure failure) noexcept
{
    switch (failure)
    {
    case RenderFailure::device_lost:
        return application::RenderFault::device_lost;
    case RenderFailure::frame_wait:
        return application::RenderFault::frame_wait;
    case RenderFailure::device_creation:
    case RenderFailure::swap_chain:
    case RenderFailure::composition:
    case RenderFailure::direct2d:
    case RenderFailure::directwrite:
        break;
    }
    return application::RenderFault::other;
}

// 裏の仕事の「届いた」の合図（ADR 0062 の決定 7）。番号を持つのはここだけ。
constexpr UINT work_message = WM_APP + 1;

// 起動の問いを最初の frame の後に出す、自分宛ての合図（ADR 0137 の決定 6）。
constexpr UINT autosave_question_message = WM_APP + 2;

// pointer_message が受けるマウスの通知とカーソル（面と本文の境のカーソル・ADR 0162 の追補 D78）。
// 本文の右クリックのメニューの入口（右の押しと離し・Shift+F10 とメニューキーの WM_CONTEXTMENU・
// #1051）。
constexpr std::array<UINT, 5> context_menu_messages{WM_RBUTTONDOWN, WM_RBUTTONUP, WM_CONTEXTMENU,
                                                    WM_SYSCOMMAND, WM_NCRBUTTONDOWN};
constexpr std::array<UINT, 11> pointer_messages{
    WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_LBUTTONUP,   WM_MBUTTONDOWN,    WM_MBUTTONUP, WM_MOUSEMOVE,
    WM_MOUSELEAVE,  WM_MOUSEWHEEL,    WM_MOUSEHWHEEL, WM_CAPTURECHANGED, WM_SETCURSOR};
// 鍵の通知とフォーカスを失ったとき・ほかのアプリから戻ったとき（WM_ACTIVATEAPP・#2226 の段 1・
// ADR 0202 の決定 3）（key_message の
// 1 本へ）。WM_SYSKEYDOWN
// は設定の面が開いている間の Alt+↓ / Alt+↑ だけ面が受け（選ぶ欄の一覧・#1926）、ほかは key_message
// が既定処理へ渡す。
constexpr std::array<UINT, 6> key_messages{WM_KEYDOWN, WM_SYSKEYDOWN, WM_KEYUP,
                                           WM_CHAR,    WM_KILLFOCUS,  WM_ACTIVATEAPP};
// 窓の大きさ・位置・画面の構成・DPI・外観の通知（frame_message の 1 本へ）。WM_MOVE と
// WM_DISPLAYCHANGE は全画面の合わせ直し（#2234・ADR 0199 の 2026-12-10 の追補の決定 5）。
constexpr std::array<UINT, 6> frame_messages{WM_GETMINMAXINFO, WM_SETTINGCHANGE, WM_SIZE,
                                             WM_MOVE,          WM_DISPLAYCHANGE, WM_DPICHANGED};

// 窓の class を登録する（#1580・ADR 0185）。
// アイコンは exe の resource を共有で引くだけ（LR_SHARED）。ファイルを読まず、解放もしない。
// 小さいアイコンは hIconSm を空にして、OS が同じ resource から合う大きさを選ぶ。
// LR_SHARED は名前で cache するので、大きさ違いを 2 回引くと同じ handle が返る。
// 覆いの子窓 CoverWindow は別の class で、アイコンを持たない。
[[nodiscard]] ATOM register_editor_class(HINSTANCE instance, WNDPROC procedure) noexcept
{
    WNDCLASSEXW registration{};
    registration.cbSize = static_cast<UINT>(sizeof(registration));
    registration.hInstance = instance;
    registration.lpfnWndProc = procedure;
    registration.lpszClassName = class_name;
    registration.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    registration.hIcon =
        static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(NENENIB_ICON_RESOURCE), IMAGE_ICON,
                                      0, 0, LR_DEFAULTSIZE | LR_SHARED));
    registration.style = CS_DBLCLKS; // 面のダブルクリック（ADR 0162）。面の外は押しと同じ。
    return RegisterClassExW(&registration);
}

// 本窓を作る（ADR 0199 の決定 6）。記録どおりなら記録の矩形で、初期値なら今日の既定で作る
// （置き直すのは place_window）。
[[nodiscard]] HWND create_editor_window(HINSTANCE instance, const core::WindowFit &fit) noexcept
{
    const auto fitted = fitted_window(fit);
    const core::LayoutRect bounds =
        fitted.has_value() ? fitted.value().bounds
                           : core::LayoutRect{CW_USEDEFAULT, CW_USEDEFAULT,
                                              CW_USEDEFAULT + core::default_window_width_dips,
                                              CW_USEDEFAULT + core::default_window_height_dips};
    return CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_ACCEPTFILES, class_name, L"NeNe Nib",
                           WS_OVERLAPPEDWINDOW, bounds.left, bounds.top, core::width_of(bounds),
                           core::height_of(bounds), nullptr, nullptr, instance, nullptr);
}
} // namespace

EditorWindow::EditorWindow(HINSTANCE instance, application::EditorController &controller,
                           WindowPorts ports, RendererSources sources)
    : instance_(instance), controller_(controller), timing_(ports.timing), wsl_(ports.wsl),
      clock_(ports.motion_clock), idle_watch_(ports.idle_watch),
      text_layouts_(sources.text_layouts), warmup_(sources.warmup)
{
}

EditorWindow::~EditorWindow()
{
    renderer_.reset();
    covering_renderer_.reset();
    if (window_ != nullptr)
    {
        DestroyWindow(window_);
    }
    if (class_ != 0)
    {
        UnregisterClassW(class_name, instance_);
    }
}

std::expected<std::unique_ptr<EditorWindow>, WindowFailure>
EditorWindow::create(HINSTANCE instance, application::EditorController &controller,
                     WindowPorts ports, RendererSources sources)
{
    auto window =
        std::unique_ptr<EditorWindow>(new EditorWindow(instance, controller, ports, sources));
    const auto ready = window->initialize();
    if (!ready)
    {
        return std::unexpected(ready.error());
    }
    return window;
}

std::expected<void, WindowFailure> EditorWindow::initialize()
{
    class_ = register_editor_class(instance_, procedure);
    if (class_ == 0)
    {
        return std::unexpected(WindowFailure::class_registration);
    }
    // 枠は WM_NCCALCSIZE で消すが、Snap・影・最小化の動きのために WS_THICKFRAME を残す（ADR
    // 0008）。 WS_EX_NOREDIRECTIONBITMAP: 再描画面を持たないので DirectComposition
    // のアルファがそのまま通る。
    // 置き場は window.v1 の記録と画面の列から core の 1 本が決める（ADR 0199 の決定 4・6）。
    const auto fit = core::window_fit(controller_.window_placement(), screen_areas());
    window_ = create_editor_window(instance_, fit);
    if (window_ == nullptr)
    {
        return std::unexpected(WindowFailure::creation);
    }
    // 窓プロシージャから this に戻る経路はここだけ（GWLP_USERDATA）。
    SetWindowLongPtrW(window_, GWLP_USERDATA, std::bit_cast<LONG_PTR>(this));
    timing_.mark(core::Milestone::window_created);
    dpi_ = GetDpiForWindow(window_);
    read_wheel_setting();
    read_hover_setting();
    read_animation_setting();
    place_window(fit);
    // 起動引数の結果を先に控える。最初の描画が出す VisibleLines の意図で last_failure は消える
    // （ADR 0010 の決定 9）。
    const auto opened = controller_.delivery();
    apply_backdrop(opened);
    shown_font_ = font_of(opened.settings);
    timing_.mark(core::Milestone::backdrop_applied);
    // 配置してから見せる。生成時に (0,0) で見せない（ADR 0008 の決定 7）。device の生成は
    // ドライバの初期化で 160 ms 掛かるので、その前に窓を見せる（ADR 0013 と追補 #1488）。
    ShowWindow(window_, shown_maximized(fit) ? SW_SHOWMAXIMIZED : SW_SHOW);
    timing_.mark(core::Milestone::window_shown);
    // 最初のフレームまで renderer_ は無い。来た入力は門が捨てる（ADR 0013 の決定 5）。
    const auto rendering = start_rendering();
    if (!rendering)
    {
        return rendering;
    }
    // 最初の frame の後の段（`.nibrc` の読みが先頭・順は opening_steps の 1 か所・#2373）。
    run_opening_steps([this, &opened](OpeningStep step) { opening_step(step, opened); });
    return {};
}

// 最初の frame の後の 1 段を写す（順は opening_steps・ADR 0206 の決定 3）。
void EditorWindow::opening_step(OpeningStep step, const application::EditorDelivery &opened)
{
    switch (step)
    {
    case OpeningStep::read_nibrc:
        // 値が違えば 1 回描き直す（描くのは窓のループの WM_PAINT）。
        send(application::ReadNibrc{});
        return;
    case OpeningStep::update_title:
        // 題名は起動引数で開いた文書にも追従する（ADR 0010 の決定 13）。
        update_title(controller_.delivery());
        return;
    case OpeningStep::announce:
        // 開けなかった理由も 1 行出す。窓が出てから出すので、利用者は空の無題で作業を続けられる。
        announce(opened);
        announce_settings(opened);
        return;
    case OpeningStep::ask_display:
        // 起動の問い（ADR 0140 の決定 2）。答えを待つ間の frame は本文を描かない
        // （display_pending）ので、最初の frame は本文の文字組みを作らずに出ている。印は最初の
        // frame の意図が消すので、起動の delivery で控えた値を読む。
        finish_display_question(opened.display_question);
        return;
    case OpeningStep::start_timers:
        start_signal_timers();
        return;
    case OpeningStep::post_autosave_question:
        // 起動の問いは最初の frame の後、メッセージの配りが始まってから（決定 6）。
        static_cast<void>(PostMessageW(window_, autosave_question_message, 0, 0));
        return;
    }
}

void EditorWindow::apply_backdrop(const application::EditorDelivery &delivery)
{
    // 非クライアントの明暗は DWM が持つので、表示値の外観をそのまま伝える（ADR 0008 の決定 9）。
    shown_appearance_ = delivery.appearance;
    const BOOL dark = delivery.appearance == core::Appearance::dark ? TRUE : FALSE;
    DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark,
                          static_cast<DWORD>(sizeof(dark)));
    // 窓の縁（角の 1 px）は帯の地 title_bar で塗る（#795）。最大化では OS が縁を描かない。
    // Windows 10 には属性が無く失敗を返すだけなので、戻り値は見ない。
    shown_border_ = core::selected_theme(delivery.settings, delivery.appearance).ui.title_bar;
    const COLORREF border = colorref_of(shown_border_);
    DwmSetWindowAttribute(window_, DWMWA_BORDER_COLOR, &border, static_cast<DWORD>(sizeof(border)));
    // 窓の角は四角（#1488）。丸めると左上と右上に小さく明るい点が出た。失敗は無視する（上と同じ）。
    static_cast<void>(square_window_corners(window_));
    // DWMWA_SYSTEMBACKDROP_TYPE（Mica）は設定しない（#1488・施主の決定 2026-11-11 夜）。build 26300
    // の DWM は四角い窓でも中身の visual だけを角で約 4 px 丸く抜き、抜けた所から Mica（ダークで
    // #202020）が左上と右上の点に見えた。帯は不透明の title_bar で塗るので（D16）見た目は Mica に
    // 依らない。一度も Mica にしないので、DWMSBT_NONE へ戻す呼び出しも要らない。
}

std::expected<void, WindowFailure> EditorWindow::start_rendering()
{
    auto renderer = create_renderer();
    if (!renderer)
    {
        return std::unexpected(WindowFailure::render);
    }
    renderer_ = std::make_unique<Direct2DRenderer>(std::move(renderer).value());
    // 帯の幅は最初の描画の前に知らせる（アクティブなタブが見える送り量に直る・ADR 0056 の決定 8）。
    static_cast<void>(controller_.apply(application::TitleBarWidth{title_bar_width()}));
    static_cast<void>(controller_.apply(body_view()));
    // frame の待ちが立たないだけなら renderer を残して描き直しを積み直す（作り直しの後も同じ数え・
    // ADR 0133 の 2026-12-15 の追補）。
    const auto drawn = draw_frame(RepaintCause::other);
    if (!drawn && step_after(drawn.error()) != application::RenderStep::skip_frame)
    {
        return std::unexpected(WindowFailure::render);
    }
    if (drawn)
    {
        retire_cover();
    }
    // 本窓に結んだら、仮の renderer の残した子窓（作れなかった・device lost の後）を外す。
    // 差し替えの途中で仮の renderer が子窓に描いている間は、本窓に描けた frame が外す。
    if (!renderer_->provisional() && covering_renderer_ == nullptr)
    {
        cover_.reset();
    }
    return {};
}

// ADR 0132 の決定 2: 本物の device がまだなら WARP で子窓に描き、本窓に WARP を結ばない。
// 本物が出来ていれば（device lost の作り直し・遅い起動）、今日どおり本窓に作る。
std::expected<Direct2DRenderer, RenderFailure> EditorWindow::create_renderer()
{
    if (!warmup_.ready())
    {
        auto covered = create_provisional_renderer();
        if (covered)
        {
            return covered;
        }
    }
    return Direct2DRenderer::create(
        window_, dpi_, timing_,
        {text_layouts_, warmup_, controller_.display_language(), std::nullopt});
}

std::expected<Direct2DRenderer, RenderFailure> EditorWindow::create_provisional_renderer()
{
    if (cover_ == nullptr)
    {
        auto cover = CoverWindow::create(instance_, window_);
        if (!cover)
        {
            return std::unexpected(RenderFailure::device_creation);
        }
        cover_ = std::move(cover).value();
        // 鍵は本窓に届ける（決定 5）。子窓が焦点を取っていたら戻す。
        if (GetFocus() == cover_->handle())
        {
            SetFocus(window_);
        }
    }
    return Direct2DRenderer::create_provisional(
        cover_->handle(), dpi_, timing_,
        {text_layouts_, warmup_, controller_.display_language(), std::nullopt});
}

void EditorWindow::place_window(const core::WindowFit &fit)
{
    const auto fitted = fitted_window(fit);
    if (!fitted.has_value())
    {
        place_at_screen_centre();
        return;
    }
    const core::LayoutRect &bounds = fitted.value().bounds;
    const auto from = static_cast<int>(fitted.value().dpi);
    const auto to = static_cast<int>(dpi_);
    SetWindowPos(window_, nullptr, bounds.left, bounds.top,
                 MulDiv(core::width_of(bounds), to, from),
                 MulDiv(core::height_of(bounds), to, from),
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void EditorWindow::place_at_screen_centre()
{
    // 大きさと位置は core の既定の 1 本（ADR 0199 の 2026-12-06 の追補）。画面を読めなければ原点。
    MONITORINFO monitor{};
    monitor.cbSize = static_cast<DWORD>(sizeof(monitor));
    core::LayoutRect work{0, 0, 0, 0};
    if (GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor) != 0)
    {
        const RECT &area = monitor.rcWork;
        work = core::LayoutRect{area.left, area.top, area.right, area.bottom};
    }
    const auto bounds = core::default_window_bounds(core::ScreenArea{work, dpi_});
    SetWindowPos(window_, nullptr, bounds.left, bounds.top, core::width_of(bounds),
                 core::height_of(bounds), SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

LRESULT CALLBACK EditorWindow::procedure(HWND window, UINT message, WPARAM word,
                                         LPARAM data) noexcept
{
    auto *self = std::bit_cast<EditorWindow *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self == nullptr)
    {
        return DefWindowProcW(window, message, word, data);
    }
    // CS_DBLCLKS の 2 回目の押しは 1 回目と同じ押しへ写す。左だけは面のダブルクリックと本文の語の
    // 選択（#1250）があるのでそのまま渡す（ADR 0162 の E4 の追補・中ボタンの続けてのタブを閉じる・
    // ADR 0056 の決定 9）。
    const UINT routed = message == WM_LBUTTONDBLCLK ? message : single_press_of(message);
    const LRESULT result = self->dispatch(routed, word, data);
    if (message == WM_NCDESTROY)
    {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        self->window_ = nullptr;
    }
    return result;
}

LRESULT EditorWindow::dispatch(UINT message, WPARAM word, LPARAM data) noexcept
{
    // マウスの通知とカーソルは pointer_message の 1 本へ（表は pointer_messages）。
    if (std::ranges::find(pointer_messages, message) != pointer_messages.end())
    {
        return pointer_message(message, word, data);
    }
    if (std::ranges::find(context_menu_messages, message) != context_menu_messages.end())
    {
        return context_menu_message(message, word, data);
    }
    if (std::ranges::find(key_messages, message) != key_messages.end())
    {
        return key_message(message, word, data);
    }
    if (std::ranges::find(frame_messages, message) != frame_messages.end())
    {
        return frame_message(message, word, data);
    }
    // OS のメッセージ番号は開いた集合なので、既定分岐だけは許される（CPP-017）。
    switch (message)
    {
    case WM_NCCALCSIZE:
        return calculate_client(word, data);
    case WM_NCACTIVATE:
        // 自分で答えて既定処理をさせない。非アクティブ化で OS に枠を描かせない（Folio ADR 0014）。
        return TRUE;
    case WM_NCPAINT:
        return 0;
    case WM_NCHITTEST:
        return hit_test(data);
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
    case WM_NCLBUTTONUP:
        return press_caption(message, word, data);
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint();
        return 0;
    case WM_DROPFILES:
        open_dropped_files(word);
        return 0;
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_ENDCOMPOSITION:
        return compose_message(message, word, data);
    case WM_CLOSE:
    case WM_QUERYENDSESSION:
    case WM_ENDSESSION:
    case WM_DESTROY:
    case WM_TIMER:
    case WM_POWERBROADCAST:
    case work_message:
    case autosave_question_message:
        return lifetime_message(message, word, data);
    default:
        break;
    }
    return DefWindowProcW(window_, message, word, data);
}

LRESULT EditorWindow::lifetime_message(UINT message, WPARAM word, LPARAM data)
{
    // 窓の終わりの 4 通と、裏の仕事の「届いた」の合図（ADR 0062 の決定 7）と、自動退避の合図
    // （ADR 0137 の決定 1・6）。
    switch (message)
    {
    case WM_CLOSE:
        close_window();
        return 0;
    case WM_QUERYENDSESSION:
        // ENDSESSION_CRITICAL でも同じに答える。止められるかは OS 次第（ADR 0133 の限界）。
        return query_session_end();
    case WM_ENDSESSION:
        // OS の終了が確定したら（word が真）一覧を書く。窓は壊さない（ADR 0059 の決定 3）。
        if (word != FALSE)
        {
            // 確かめずに閉じるので、捨てた印は立てない（未保存の退避は残る・ADR 0137 の決定 5）。
            // 窓は隠さない。見える窓の無いアプリは 5 秒で OS に終わらされ、書く時間が縮む
            // （ADR 0133 の追補 #1340）。
            close_through(ClosingRoute::session_ends,
                          application::EndSession{.reason = application::SessionEnd::window_closed,
                                                  .placement = fullscreen_.placement_of(window_)});
        }
        return 0;
    case WM_DESTROY:
        end_selection_drag();
        KillTimer(window_, autosave_timer);
        KillTimer(window_, language_server_timer);
        KillTimer(window_, std::to_underlying(WindowTimer::caret_motion));
        KillTimer(window_, std::to_underlying(WindowTimer::idle_play));
        forget_display_state();
        stop_preview_timer();
        PostQuitMessage(0);
        return 0;
    case WM_TIMER:
        receive_timer(word);
        return 0;
    case WM_POWERBROADCAST:
        return read_display_state(word, data);
    case work_message:
        receive_work();
        return 0;
    case autosave_question_message:
        offer_autosave();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window_, message, word, data);
}

LRESULT EditorWindow::calculate_client(WPARAM word, LPARAM data) noexcept
{
    if (word != TRUE)
    {
        return DefWindowProcW(window_, WM_NCCALCSIZE, word, data);
    }
    // 枠を 0 にして client を窓全体に広げる。最大化のときだけ縁の分を内側へ寄せる（ADR 0008）。
    // 全画面の間は最大化から入っても寄せない（client ＝ モニターの全部・ADR 0199 の 2026-12-10 の
    // 追補の決定 5）。
    if (fullscreen_.insets_client(window_))
    {
        auto *parameters = std::bit_cast<NCCALCSIZE_PARAMS *>(data);
        const int border = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi_) +
                           GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi_);
        parameters->rgrc[0].left += border;
        parameters->rgrc[0].top += border;
        parameters->rgrc[0].right -= border;
        parameters->rgrc[0].bottom -= border;
    }
    return 0;
}

void EditorWindow::limit_size(LPARAM data) const noexcept
{
    // 窓の最小の大きさは core が決める（ADR 0056 の決定 8）。窓はそれを OS へ写すだけ。
    auto *limits = std::bit_cast<MINMAXINFO *>(data);
    const auto minimum = core::minimum_window(dpi_);
    limits->ptMinTrackSize.x = core::width_of(minimum);
    limits->ptMinTrackSize.y = core::height_of(minimum);
}

// 窓が壊れるまで張る 30 秒ごとの合図（張れなければ合図が来ないだけ）。自動退避（ADR 0137 の
// 決定 1）と言語サーバーの古さ（ADR 0160 の決定 6）。
void EditorWindow::start_signal_timers()
{
    static_cast<void>(SetTimer(window_, autosave_timer, autosave_interval_milliseconds, nullptr));
    static_cast<void>(
        SetTimer(window_, language_server_timer, language_server_interval_milliseconds, nullptr));
}

std::function<void()> EditorWindow::work_signal() const
{
    const HWND window = window_;
    // 戻り値は見ない。壊れた窓への post は失敗するだけで、合図を落としてよい（決定 7）。
    return [window] { static_cast<void>(PostMessageW(window, work_message, 0, 0)); };
}

void EditorWindow::invalidate(RepaintCause cause) noexcept
{
    // 前の WM_PAINT から積んだ理由に合わせる（1 つでも other なら other・InvalidateRect の成否と
    // paint_pending_ には依らない）。
    held_cause_ = merged_cause(held_cause_, cause);
    if (window_ != nullptr && !paint_pending_)
    {
        // 失敗した要求は覚えず、次の変更で同じ入口から再要求する。
        paint_pending_ = InvalidateRect(window_, nullptr, FALSE) != FALSE;
    }
}

void EditorWindow::paint()
{
    // 積んだ理由を読んで空に戻す。積まずに来た WM_PAINT（OS が起こした描き直し）は other。
    const auto cause = std::exchange(held_cause_, std::nullopt).value_or(RepaintCause::other);
    // 無効領域を先に消してから描く。描いている間に来た変更は次の WM_PAINT が拾う。
    ValidateRect(window_, nullptr);
    // 描画中の再要求を落とさないよう、present より前に次の無効化を受け付ける。
    paint_pending_ = false;
    present(cause);
}

void EditorWindow::update_title(const application::EditorDelivery &delivery)
{
    std::wstring title = widen(delivery.document.title.text()) + title_suffix;
    if (title == window_title_)
    {
        return;
    }
    window_title_ = std::move(title);
    SetWindowTextW(window_, window_title_.c_str());
}

void EditorWindow::close_window()
{
    // 描画を失った後の終わりは abandon が持つ。その確認の間に届いた WM_CLOSE は見送る。
    if (rendering_failed_)
    {
        return;
    }
    end_window(application::ExitCause::user_close, application::SessionEnd::window_closed);
}

void EditorWindow::end_window(application::ExitCause cause, application::SessionEnd reason)
{
    const auto unsaved = application::unsaved_tab_count(controller_.documents());
    const auto plan = application::exit_plan(cause, unsaved);
    // 描けない窓で取消の無い箱を聞く間だけ下地を掛ける（#1499・窓はこの後必ず壊れる）。
    if (needs_question_backdrop(plan))
    {
        // 失敗（属性の無い Windows 10 と 11 21H2）でも箱は出す。
        // 下地は見た目だけで、未保存の本文を守る問い（ADR 0133）を止めない。
        static_cast<void>(show_question_backdrop(window_));
    }
    switch (plan)
    {
    case application::ExitPlan::leave_now:
        break;
    case application::ExitPlan::confirm_each_tab:
        // 取り消しか保存の失敗でそこで止め、窓を閉じない。それまでに保存したタブは保存されたまま。
        if (!confirm_unsaved_tabs(&EditorWindow::confirm_discard))
        {
            return;
        }
        break;
    case application::ExitPlan::confirm_each_tab_without_cancel:
        if (!confirm_unsaved_tabs(&EditorWindow::confirm_lost_tab))
        {
            return;
        }
        break;
    case application::ExitPlan::block_session_end:
        // OS の終了を止めるのは WM_QUERYENDSESSION の受け手（#493）。窓は続ける。
        return;
    }
    leave(reason);
}

void EditorWindow::leave(application::SessionEnd reason)
{
    // 来る道（end_window と最後のタブの close_tab）は未保存のタブをすべて確かめ済み。ここで残る
    // 未保存は使う人が「いいえ」と答えて捨てたもの（ADR 0137 の決定 5）。描画を失った後に箱を
    // 出せなかったタブがあれば、捨てたことにしない（ADR 0133 の追補 #1282）。
    close_through(
        ClosingRoute::window_closes,
        // 置き方は隠す段の前に読む（ADR 0199 の決定 7）。全画面の間は入る前の置き方
        // （2026-12-10 の追補の決定 6）。
        leaving_session(reason, lost_tabs_,
                        application::next_unsaved_tab(controller_.documents(), 0).has_value(),
                        fullscreen_.placement_of(window_)));
}

void EditorWindow::close_through(ClosingRoute route, const application::EndSession &intent)
{
    run_closing_steps(route, [this, &intent](ClosingStep step) { close_step(step, intent); });
}

void EditorWindow::close_step(ClosingStep step, const application::EndSession &intent)
{
    switch (step)
    {
    case ClosingStep::cancel_composition:
        // 隠すと届く WM_KILLFOCUS で IME が変換を確定すると、確認を通り抜けた本文に CommitText が
        // 入って未保存が生まれる。IME の側の変換を捨て、写しも消してから隠す。
        cancel_ime_composition();
        end_composition();
        return;
    case ClosingStep::hide_window:
        // 書き込みを待つ間に窓とタスクバーのボタンを残さない。子の覆い窓も一緒に消える。
        ShowWindow(window_, SW_HIDE);
        return;
    case ClosingStep::remember_session:
        remember_session(intent);
        return;
    case ClosingStep::release_session_block:
        // 壊す窓に立てた OS の終了を止める理由は、書き終えてから外す（ADR 0133 の決定 4）。確認を
        // 通り抜けたので残る未保存は捨てると決めたもの。
        if (shutdown_blocked_)
        {
            static_cast<void>(ShutdownBlockReasonDestroy(window_));
            shutdown_blocked_ = false;
        }
        return;
    case ClosingStep::destroy_window:
        DestroyWindow(window_);
        return;
    }
    std::unreachable();
}

LRESULT EditorWindow::query_session_end()
{
    const auto unsaved = application::unsaved_tab_count(controller_.documents());
    switch (application::exit_plan(application::ExitCause::session_end, unsaved))
    {
    case application::ExitPlan::block_session_end:
        // OS が「終了を妨げています」と理由を見せる。使う人が戻ってから今日の確認を通す。
        // 立てた理由が残っている間は印を落とさない（2 回目の失敗で OS 側の理由が外れ残らない）。
        // 理由の文は状態の表示言語で引く（decisions の 5）。
        shutdown_blocked_ = shutdown_blocked_ ||
                            ShutdownBlockReasonCreate(
                                window_, wide_ui_text(core::UiMessage::os_shutdown_block_reason,
                                                      controller_.display_language())
                                             .c_str()) != FALSE;
        return FALSE;
    case application::ExitPlan::leave_now:
        release_session_block();
        return TRUE;
    case application::ExitPlan::confirm_each_tab:
    case application::ExitPlan::confirm_each_tab_without_cancel:
        // session_end はこの 2 つを返さない（--exit-plan）。返ったら止めるほうへ倒す。
        return FALSE;
    }
    std::unreachable();
}

void EditorWindow::release_session_block()
{
    if (!shutdown_blocked_ || window_ == nullptr ||
        application::unsaved_tab_count(controller_.documents()) != 0)
    {
        return;
    }
    static_cast<void>(ShutdownBlockReasonDestroy(window_));
    shutdown_blocked_ = false;
}

void EditorWindow::remember_session(const application::EndSession &intent)
{
    // send を通さない。send の後半（IME・題名・告知・無効化）は壊れていく窓に触れるので、
    // 一覧を書くだけの意図には要らない（書けなくても何も出さない・ADR 0059 の決定 3）。
    static_cast<void>(controller_.apply(intent));
}

void EditorWindow::change_dpi(WPARAM word, LPARAM data)
{
    // 境のドラッグ中に DPI が変わったら、Esc と同じく押す前の幅へ戻す（#1387 の F-4）。
    static_cast<void>(cancel_explorer_divider());
    dpi_ = static_cast<UINT>((word >> 16U) & 0xFFFFU);
    // 全画面の間は勧めの矩形の代わりに、その矩形の載るモニターの全部（ADR 0199 の 2026-12-10 の
    // 追補の決定 5）。
    const RECT placed = fullscreen_.dpi_bounds(*std::bit_cast<const RECT *>(data));
    SetWindowPos(window_, nullptr, placed.left, placed.top, placed.right - placed.left,
                 placed.bottom - placed.top, SWP_NOZORDER | SWP_NOACTIVATE);
    if (renderer_ != nullptr && !renderer_->set_dpi(dpi_) && !recover())
    {
        abandon();
        return;
    }
    // 物理画素の大きさが変わらなくても DIP の幅は変わる（ADR 0056 の決定 8）。
    send(application::TitleBarWidth{title_bar_width()});
    send(body_view());
    invalidate(RepaintCause::other);
}

std::expected<void, RenderFailure> EditorWindow::draw_frame(RepaintCause cause)
{
    // 写しの上に描く frame（演出だけが進む）は本文の文字組みの保持の frame を回さない（育ても
    // 捨てもしない・ADR 0203 の 2026-12-09 の追補）。frame の演出の有無は idle_play_running
    // と同じ。
    const auto paint = renderer_->prepare_frame(cause, controller_.idle_play_running());
    const bool whole = paints_whole(paint);
    if (whole)
    {
        text_layouts_.begin_frame();
    }
    auto frame = controller_.frame();
    // ミニマップを押している間は見えている範囲の面を濃くする（#1487・押しの覚えは窓が持つ）。
    if (frame.minimap.has_value())
    {
        frame.minimap.value().pressed = minimap_grab_.has_value();
    }
    // 打鍵の道の段（#844）。frame を作り終えた直後・描く前。
    timing_.mark(core::Milestone::frame_built);
    renderer_->allow_caret_motion(animation_setting_, caret_motion_generation_);
    renderer_->allow_caret_sparks(animation_setting_, caret_sparks_generation_);
    idle_play_shown_ = frame.idle_play.has_value()
                           ? std::optional<std::uint32_t>{frame.idle_play.value().serial}
                           : std::nullopt;
    const auto drawn =
        frame.layout_failure.has_value()
            ? std::expected<void, RenderFailure>{std::unexpected(RenderFailure::directwrite)}
            : renderer_->render(frame, timing_, paint);
    if (whole)
    {
        text_layouts_.end_frame();
    }
    if (drawn)
    {
        skipped_frames_ = 0;
        sound_after_frame(
            controller_, [this, &frame] { mark_presented(frame); }, [this] { settle_presented(); });
    }
    return drawn;
}

void EditorWindow::mark_presented(const application::EditorFrame &frame)
{
    presented_.presented(frame.display_pending, timing_);
    if (application::composing(frame))
    {
        place_candidate_window();
    }
    signal_first_frame();
}

void EditorWindow::settle_presented()
{
    // この前と途中の send は、文字組みの失敗の作り直しにも失敗すると renderer_ を手放して終わりへ
    // 進む（abandon・ADR 0133）。読む前に毎回確かめる。
    if (renderer_ == nullptr)
    {
        return;
    }
    follow_caret_motion();
    // プレビューの送りを畳んで位置が変わったら 1 回だけ返す（#1894・変わらなければ送らないので、
    // この合図で frame を作り続けない）。
    if (const auto settled = renderer_->preview_settled(); settled.has_value())
    {
        send(settled.value());
    }
    if (renderer_ == nullptr)
    {
        return;
    }
    // 設定の面の配置が変わって送りを寄せて描いたときも同じ（#2523）。
    if (const auto settled = renderer_->take_settings_settled(); settled.has_value())
    {
        send(settled.value());
    }
}

void EditorWindow::signal_first_frame()
{
    // 節目 frame_presented を打った後（起動の速さの節目の外）に 1 回だけ。2 回目からは何もしない
    // （device lost の作り直しと本物の device の採用の後の frame でも送らない）。
    if (std::exchange(first_frame_signaled_, true))
    {
        return;
    }
    send(application::FirstFramePresented{});
}

void EditorWindow::present(RepaintCause cause)
{
    if (renderer_ == nullptr)
    {
        return;
    }
    const auto drawn = draw_frame(cause);
    if (drawn)
    {
        // ふだんの frame は比べ 1 つで返る（差し替えの途中だけ子窓を外す）。
        if (covering_renderer_ != nullptr)
        {
            retire_cover();
        }
        return;
    }
    follow_failed_frame(drawn.error());
}

application::RenderStep EditorWindow::step_after(RenderFailure failure)
{
    const auto next = application::render_step(render_fault_of(failure), skipped_frames_);
    skipped_frames_ = next.skipped_frames;
    if (next.step == application::RenderStep::skip_frame)
    {
        invalidate(RepaintCause::other);
    }
    return next.step;
}

void EditorWindow::follow_failed_frame(RenderFailure failure)
{
    // device lost と、frame の待ちが続けて立たなかったときは作り直して 1 回だけやり直す。それ以外と
    // 作り直しの後の失敗は終わりへ（ADR 0007 / ADR 0133 とその 2026-12-15 の追補）。recover は古い
    // renderer を先に解放する。同じ HWND に DComp の target を 2 つ作らない（ADR 0132 の決定 6）。
    switch (step_after(failure))
    {
    case application::RenderStep::skip_frame:
        return;
    case application::RenderStep::recover:
        if (recover())
        {
            return;
        }
        break;
    case application::RenderStep::abandon:
        break;
    }
    abandon();
}

bool EditorWindow::provisional() const noexcept
{
    return renderer_ != nullptr && renderer_->provisional();
}

// ADR 0132 の決定 3: 本窓に本物の renderer を作って同じ frame を出し、その Commit が
// DWM に取り込まれ、DWM の次の合成が終わるのを待ってから、仮の renderer を解放して
// 子窓を壊す（子窓が消えた後に何も載らない面が見える余地を塞ぐ）。本窓に作れなければ終了へ
// （device lost の 2 度目と同じ・ADR 0007）。
void EditorWindow::adopt_device()
{
    if (!provisional())
    {
        return;
    }
    // DirectWrite の factory と書式は device に依らないので、仮の renderer の箱を渡す
    // （DPI と表示言語が違えば受け手が作り直す・#2370）。
    // 仮の renderer は子窓に結んだまま残り、同じ書式を共有する。
    auto adopted = Direct2DRenderer::create(
        window_, dpi_, timing_,
        {text_layouts_, warmup_, controller_.display_language(), renderer_->text_formats()});
    if (!adopted)
    {
        abandon();
        return;
    }
    // 仮の renderer は子窓に結んだまま残し、本窓に描けた frame が retire_cover で外す。frame の
    // 待ちで飛ばした間も子窓の絵が見える（ADR 0133 の 2026-12-15 の追補・#2287 のレビュー m1）。
    covering_renderer_ =
        std::exchange(renderer_, std::make_unique<Direct2DRenderer>(std::move(adopted).value()));
    // 子窓（WARP）で数えた待ちの切れは本物の device へ持ち越さない（#2287 のレビュー 2 の n1）。
    skipped_frames_ = 0;
    const auto drawn = draw_frame(RepaintCause::other);
    if (!drawn)
    {
        follow_failed_frame(drawn.error());
        return;
    }
    retire_cover();
}

void EditorWindow::retire_cover()
{
    // 差し替えの途中でなければ何もしない（起動と作り直しの frame）。
    if (covering_renderer_ == nullptr)
    {
        return;
    }
    // 待てなくても差し替えは続ける（子窓を壊すのが 1 frame 早まるだけ）。Commit の取り込みの
    // 後に DWM の次の合成も待つ。Commit だけでは子窓が消えた直後の 1 frame に Mica が見えた
    // （verify-window の差し替えの標本・ADR 0132 の限界）。
    static_cast<void>(renderer_->wait_for_commit());
    static_cast<void>(DwmFlush());
    timing_.mark(core::Milestone::device_adopted);
    covering_renderer_.reset();
    cover_.reset();
}

bool EditorWindow::recover()
{
    // 古い renderer（swap chain と device）を先に手放してから作る。2 つを同時に持たない。書式の箱は
    // 渡さない（文字組みの失敗の作り直しも通るので、factory と書式も作り直す・#2370）。
    renderer_.reset();
    return start_rendering().has_value();
}

bool EditorWindow::survives_layout(const application::EditorDelivery &delivery)
{
    if (!delivery.layout_failure.has_value())
    {
        return true;
    }
    switch (delivery.layout_failure.value())
    {
    case application::TextLayoutFailure::inconsistent:
        // 問いの往復の契約の破れは作り直しでは直らない。鍵は拒否済みで知らせは application が
        // 立てたので、作り直さずに残りを写す（ADR 0133 の追補 2026-10-18）。
        return true;
    case application::TextLayoutFailure::unavailable:
        break;
    }
    // 文字組みの失敗も 1 回だけ作り直し、作り直せたら意図の残りを写す（ADR 0133）。描画を失った後の
    // 終わりの途中（保存）では作り直さず、保存の失敗の理由を見せるために残りを写す。
    if (rendering_failed_ || recover())
    {
        return true;
    }
    abandon();
    return false;
}

void EditorWindow::abandon()
{
    // 終わりの確認の中（保存・タブの切り替え）で届いた失敗は、いま進んでいる終わりに任せる。
    if (rendering_failed_)
    {
        return;
    }
    rendering_failed_ = true;
    renderer_.reset();
    covering_renderer_.reset();
    if (window_ == nullptr)
    {
        return;
    }
    end_window(application::ExitCause::rendering_lost, application::SessionEnd::rendering_lost);
}

bool EditorWindow::rendering_failed() const noexcept
{
    return rendering_failed_;
}

HWND EditorWindow::handle() const noexcept
{
    return window_;
}
} // namespace nenenib::ui::win32
