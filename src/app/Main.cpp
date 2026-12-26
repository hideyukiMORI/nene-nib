// 合成ルート（ARC-006）。ポートに実装を結び、窓を作り、メッセージループを回し、終了コードを返す。
// 端末出力の代わりは「起動できなかった理由 1 行」の MessageBoxW だけで、ログには使わない。
#include "AbsolutePath.hpp"
#include "BodyTextLayouts.hpp"
#include "DeviceWarmup.hpp"
#include "EditorController.hpp"
#include "EditorWindow.hpp"
#include "EmbeddedTypingSounds.hpp"
#include "LastResortArming.hpp"
#include "LocalSettingsPath.hpp"
#include "Milestone.hpp"
#include "OpenDocument.hpp"
#include "ResolvedLanguage.hpp"
#include "ServerSearch.hpp"
#include "SystemFontFamilies.hpp"
#include "TemporaryFiles.hpp"
#include "TypingSoundSource.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "Utf16.hpp"
#include "Win32AppearanceAdapter.hpp"
#include "Win32AutosaveAdapter.hpp"
#include "Win32Bell.hpp"
#include "Win32BookmarkAdapter.hpp"
#include "Win32ClipboardAdapter.hpp"
#include "Win32Clock.hpp"
#include "Win32CodePageAdapter.hpp"
#include "Win32Distribution.hpp"
#include "Win32DocumentReader.hpp"
#include "Win32FileAdapter.hpp"
#include "Win32FileEntryAdapter.hpp"
#include "Win32FileStampAdapter.hpp"
#include "Win32FolderAdapter.hpp"
#include "Win32FolderBookmarkAdapter.hpp"
#include "Win32FontCollationAdapter.hpp"
#include "Win32HistoryAdapter.hpp"
#include "Win32IdleWatch.hpp"
#include "Win32ImageAdapter.hpp"
#include "Win32LanguageRootAdapter.hpp"
#include "Win32LanguageServer.hpp"
#include "Win32LanguageServerSearch.hpp"
#include "Win32LinkOpenAdapter.hpp"
#include "Win32MarkdownAdapter.hpp"
#include "Win32MotionClock.hpp"
#include "Win32NibrcAdapter.hpp"
#include "Win32PreviewAdapter.hpp"
#include "Win32Printer.hpp"
#include "Win32ProjectSearchAdapter.hpp"
#include "Win32RevealAdapter.hpp"
#include "Win32SessionAdapter.hpp"
#include "Win32SettingsAdapter.hpp"
#include "Win32ShellRegistration.hpp"
#include "Win32SnippetAdapter.hpp"
#include "Win32StartListAdapter.hpp"
#include "Win32ThemeAdapter.hpp"
#include "Win32TimingAdapter.hpp"
#include "Win32TypingSound.hpp"
#include "Win32UiLanguage.hpp"
#include "Win32WindowPlacementAdapter.hpp"
#include "Win32Worker.hpp"
#include "Win32WslDistributions.hpp"
#include "WindowFailure.hpp"

#include <windows.h>

#include <objbase.h>
#include <shellapi.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
// 合成ルートの adapter の名前空間（run の行を関数長の上限に収める）。
namespace nib_adapters = nenenib::adapters::win32;
// 置き場の関数のうち、名前空間を付けると run の 1 行に収まらないもの。
using nib_adapters::local_folder_bookmark_path;
using nib_adapters::local_window_placement_path;

constexpr wchar_t product_name[] = L"NeNe Nib";

// タイプライターの音の素材（ADR 0211）。adapter と、controller に渡す値はどちらもここから取る。
// exe に埋めた音で、読むのは音をオンにしたときの準備の仕事だけ。
constexpr nib_adapters::TypingSoundSource sound_source(&nib_adapters::embedded_typing_sounds);

nenenib::core::UiMessage reason_of(nenenib::ui::win32::WindowFailure failure) noexcept
{
    switch (failure)
    {
    case nenenib::ui::win32::WindowFailure::class_registration:
        return nenenib::core::UiMessage::app_error_window_class;
    case nenenib::ui::win32::WindowFailure::creation:
        return nenenib::core::UiMessage::app_error_window_create;
    case nenenib::ui::win32::WindowFailure::render:
        return nenenib::core::UiMessage::app_error_rendering_start;
    }
    std::unreachable();
}

// 起動できなかった理由の 1 行。設定を読む前の失敗なので、文の言語は OS の観測だけで解決する
// （ADR 0123 の追補 2026-11-13・decisions の 5）。観測は失敗の道でだけ行い、起動の道の費用を
// 足さない。表の文は検証済みの UTF-8 なので変換は失敗しない（失敗なら空の本文で出す）。
int report(nenenib::core::UiMessage reason)
{
    nenenib::adapters::win32::Win32UiLanguage observer;
    const auto language = nenenib::core::resolved_language(
        nenenib::core::DisplayLanguageChoice::system, observer.observe());
    const auto text =
        nenenib::core::to_utf16(nenenib::core::ui_text(reason, language)).value_or(std::wstring{});
    MessageBoxW(nullptr, text.c_str(), product_name, MB_OK | MB_ICONERROR);
    return 1;
}

// 速さの計測の出力先。付いていれば Win32TimingAdapter が記録状態で動く（ADR 0011 の決定 2）。
constexpr wchar_t measure_option[] = L"--measure";

// 引数は 1 度だけ取り出して持ち回る。CommandLineToArgvW を呼ぶ場所はここだけ（ARC-001）。
[[nodiscard]] std::vector<std::wstring> command_arguments()
{
    int count = 0;
    wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (arguments == nullptr || count < 1)
    {
        LocalFree(arguments);
        return {};
    }
    const std::span<wchar_t *> given(arguments, static_cast<std::size_t>(count));
    std::vector<std::wstring> result;
    for (const wchar_t *argument : given.subspan(1))
    {
        result.emplace_back(argument);
    }
    LocalFree(arguments);
    return result;
}

[[nodiscard]] std::wstring option_value(const std::vector<std::wstring> &given,
                                        std::wstring_view name)
{
    for (std::size_t index = 0; index + 1 < given.size(); ++index)
    {
        if (given[index] == name)
        {
            return given[index + 1];
        }
    }
    return {};
}

// 選択肢とその値を飛ばした引数がどれもファイル（ADR 0010 の決定 11・ADR 0056 の決定 13）。
// 絶対パスにできない引数はタブにしない。開けるかどうかは controller の OpenDocument が決める。
[[nodiscard]] std::vector<nenenib::application::OpenDocument>
initial_documents(const std::vector<std::wstring> &given)
{
    std::vector<nenenib::application::OpenDocument> documents;
    std::size_t index = 0;
    while (index < given.size())
    {
        if (given[index] == measure_option)
        {
            index += 2;
            continue;
        }
        const auto path = nenenib::adapters::win32::absolute_file_path(given[index]);
        if (path.has_value())
        {
            documents.push_back(nenenib::application::OpenDocument{path.value()});
        }
        ++index;
    }
    return documents;
}

// 届いているメッセージを全部処理する。WM_QUIT を取ったら偽。
[[nodiscard]] bool drain_messages()
{
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != FALSE)
    {
        if (message.message == WM_QUIT)
        {
            return false;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return true;
}

// 言語サーバーの handle（出ている読み・書き・起きている子・退く子）をメッセージと一緒に待ち、
// 立った 1 つを adapter に渡す（ADR 0160 の決定 2）。handle の列は次に adapter を呼ぶまでしか
// 有効でないので、立った handle を写してから渡す。待てなければ（WAIT_FAILED）メッセージだけを
// 待つ。WM_QUIT を取ったら偽。
[[nodiscard]] bool pump_language_server(nenenib::adapters::win32::Win32LanguageServer &server)
{
    const auto handles = server.waitable_handles();
    const auto count = static_cast<DWORD>(handles.size());
    const DWORD woken = MsgWaitForMultipleObjectsEx(count, handles.data(), INFINITE, QS_ALLINPUT,
                                                    MWMO_INPUTAVAILABLE);
    if (woken < WAIT_OBJECT_0 + count)
    {
        const HANDLE raised = handles[woken - WAIT_OBJECT_0];
        server.completed(raised);
    }
    if (woken == WAIT_FAILED)
    {
        static_cast<void>(WaitMessage());
    }
    return drain_messages();
}

// 最初の frame を WARP で描いている間だけ、device の箱の event B もメッセージと一緒に待ち、
// 立てば本物の device へ差し替える（ADR 0132 の決定 4）。スレッド・タイマー・窓メッセージの
// 番号は足さない。仮でなくなれば言語サーバーの handle とメッセージを待つループに移り、二度と
// 入らない（言語サーバーの handle が無ければ今日の GetMessageW のループと同じ待ち）。
void pump_messages(nenenib::ui::win32::EditorWindow &window,
                   nenenib::ui::win32::DeviceWarmup &warmup,
                   nenenib::adapters::win32::Win32LanguageServer &server)
{
    while (window.provisional())
    {
        HANDLE event = warmup.event();
        const DWORD woken =
            MsgWaitForMultipleObjectsEx(1, &event, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        // 待てなかったとき（WAIT_FAILED）も差し替えを呼び、必ず仮を抜ける（take() が B を待つ・
        // 本窓に作れなければ終了へ）。
        if (woken != WAIT_OBJECT_0 + 1)
        {
            window.adopt_device();
        }
        if (!drain_messages())
        {
            return;
        }
    }
    while (pump_language_server(server))
    {
    }
}

// 設定の置き場を求め、前の起動が残した一時ファイルをそこから回収する（ADR 0135 の決定 3 の
// (b)）。application の port を通らないので、起動の道の port の回数（verify_quiet_paths）は
// 変わらない。
auto reclaimed_settings_paths()
{
    auto paths = nenenib::adapters::win32::local_settings_paths();
    if (paths)
    {
        nenenib::adapters::win32::reclaim_temporaries_beside(
            nenenib::adapters::win32::settings_path(
                paths.value(), nenenib::adapters::win32::newest_settings_version));
    }
    return paths;
}

// --measure があれば節目の書き先を結ぶ。
void bind_measure(nenenib::adapters::win32::Win32TimingAdapter &timing,
                  const std::vector<std::wstring> &given)
{
    const std::wstring measure = option_value(given, measure_option);
    if (!measure.empty())
    {
        timing.bind(measure);
    }
}

// OpenClipboard に要る HWND は窓ができてから渡す（ADR 0009 の決定 5）。言語サーバーの子と
// パイプ（ADR 0160 の決定 2）の「届いた」の合図も窓ができてから結ぶ（それまでは pump が回らない
// ので handle の立ちも来ない・番号は下の work_signal と同じ・設定の lsp がオフなら子は起きない）。
void bind_window_handle(const nenenib::ui::win32::EditorWindow &window,
                        nenenib::adapters::win32::Win32ClipboardAdapter &clipboard,
                        nenenib::adapters::win32::Win32LanguageServer &language_server)
{
    clipboard.bind(window.handle());
    language_server.bind(window.work_signal());
}

// 「届いた」の合図は窓ができてから渡す。番号と HWND は ui が持ち、adapters は知らない（ADR 0062
// の決定 7）。同じフォルダ・自動退避・Markdown のプレビュー（ADR 0155 の決定 5）・開く道の読み
// （ADR 0159 の決定 9）・プレビューの画像（ADR 0155 の追補 54）・全文検索（ADR 0167 の決定 4）の
// adapter が同じワーカーを借りる。起動の引数の読みは窓より先に頼まれる
// ので、開く道の読みはそれより前に届いた結果を bind のときに 1 回知らせる。
template <typename... Adapters>
void bind_work_signal(const nenenib::ui::win32::EditorWindow &window, Adapters &...adapters)
{
    (adapters.bind(window.work_signal()), ...);
}

// ワーカーの最初の仕事（device の生成・ADR 0131）。同じ仕事の頭で、最後の砦の手続きをワーカーの
// スレッドにも置く（std::set_terminate はスレッドごと・ADR 0137 の追補 #1625）。post の順と回数は
// 変えない。
void make_device_first(nenenib::adapters::win32::Win32Worker &worker,
                       nenenib::ui::win32::DeviceWarmup &warmup)
{
    worker.post(
        [&warmup](const std::stop_token &stop)
        {
            nib_adapters::arm_last_resort_thread();
            warmup.make(stop.stop_requested());
        });
}

// 最後の砦（ADR 0137 の追補 #1625）。UI スレッドで捕まえていない例外が上ったら、決定 9 と同じ退避を
// 1 回だけ回してから既定の終わり方へ渡す（箱は出さない・使う人への知らせは次の起動の復元の問い）。
// controller の直後に作り、先に壊す。
[[nodiscard]] nib_adapters::LastResortArming
last_resort_for(nenenib::application::EditorController &controller)
{
    return nib_adapters::LastResortArming([&controller]
                                          { return controller.back_up_before_defect(); });
}

// 裏の仕事のワーカー 1 本と、それを借りて同じフォルダを読む adapter（ADR 0062 の決定 5・10）。
// スレッドはここでは起きず、最初の仕事で起きる。controller より先に宣言して後に壊す
// （壊れる順は 窓 → controller → adapter → ワーカー → device の箱）。
// device の箱は仕事に借りられるので worker より先に宣言して後に壊す。最初の仕事として
// device を作り始め、窓を作って見せる間に重ねる（ADR 0131 の決定 2）。
// Markdown プレビューの画像の口（ADR 0155 の追補 53・54）も同じ worker を
// 借りてファイルを読み WIC で復号し（壊れる順は folders と同じ）、
// 窓ができてから合図を結ぶ（bind_work_signal）。
// Markdown の解析（ADR 0155 の決定 5・壊れる順は folders と同じ）と探して見る面のプレビューの窓
// （ADR 0189 の決定 4）とエクスプローラーで場所を開く口（ADR 0078 の追補 #1790）と
// プレビューのリンクを OS に渡す口（#1869 の段 L2）と、設定の面を開いたときに言語サーバーを
// 探す口（#1945）も同じワーカーを借りる。
// 起動画面の履歴とブックマークの 1 回の読み（ADR 0172 の決定 3）も同じワーカーを借り、
// 頼むのは最初の frame の合図のときだけ。履歴と明示登録（ADR 0063）の adapter はその仕事が
// 借りるので、ワーカーより先に作って後に壊す。
// タイプライターの音（ADR 0211）も同じワーカーを借りる。既定のオフの間は、仕事も
// DLL の読み込みも、埋めた音の読みも起きない。
// 表示言語の観測（ADR 0123 の追補 2026-11-13 の決定 2）は controller が起動の 1 回だけ呼ぶ。
// 字体の一覧は ui/win32 が DirectWrite から読み、adapters が OS の照合順に並べる（#696）。
// 起動の最初の節目 document_opened は、引数の解析・adapters の構築・
// 起動引数の読み込みと復号の後（Issue #19）。
// 前回のタブの一覧は窓が閉じるときに書き、引数の無い起動で読む（ADR 0059 の決定 2・3・6）。
// 閉じたファイルの履歴は閉じたときに書き、Ctrl+P の面を開くときに読む（ADR 0060 決定 8）。
// 窓が controller を通さずに借りる port（ADR 0011 の決定 1・ADR 0162 の追補 #1450・ADR 0192 の
// 決定 3・ADR 0203 の決定 1）。WSL の一覧の読み手と動きの時計と放置を見る口は窓が生きている間
// ずっと 1 つ。
nenenib::ui::win32::WindowPorts window_ports(nenenib::application::TimingPort &timing)
{
    static nib_adapters::Win32WslDistributions wsl(nib_adapters::wsl_lxss_key);
    static nenenib::adapters::win32::Win32MotionClock motion;
    static nenenib::adapters::win32::Win32IdleWatch idle;
    return {timing, wsl, motion, idle};
}

// 窓が借りる合成の部品（節目の受け手・本文の文字組み・device の箱・クリップボード・言語サーバー）。
using WindowParts =
    std::tuple<nenenib::application::TimingPort &, nenenib::ui::win32::BodyTextLayouts &,
               nenenib::ui::win32::DeviceWarmup &,
               nenenib::adapters::win32::Win32ClipboardAdapter &,
               nenenib::adapters::win32::Win32LanguageServer &>;

// 窓を作って見せ、合図を結んでメッセージを回す（run の後半・順は前と同じ）。窓は controller より
// 後に作り、先に壊す（この関数の終わり）。work は窓ができてから「届いた」の合図を結ぶ adapter。
template <typename... Adapters>
int run_window(HINSTANCE instance, nenenib::application::EditorController &controller,
               const WindowParts &parts, Adapters &...work)
{
    const auto &[timing, text_layouts, warmup, clipboard, language_server] = parts;
    // 文書を開き終えた節目（run の controller
    // を作り終えた直後と同じ点・合成ルートの関数の長さのため ここで刻む・#1014）。
    timing.mark(nenenib::core::Milestone::document_opened);
    const auto window = nenenib::ui::win32::EditorWindow::create(
        instance, controller, window_ports(timing),
        {text_layouts, warmup, controller.display_language(), std::nullopt});
    if (!window)
    {
        return report(reason_of(window.error()));
    }
    bind_window_handle(*window.value(), clipboard, language_server);
    bind_work_signal(*window.value(), work...);
    pump_messages(*window.value(), warmup, language_server);
    return window.value()->rendering_failed() ? 1 : 0;
}

// `.nibrc` の書き直しの lock。ホームではなく設定の置き場に作る（ADR 0206 の決定 2）。
std::optional<nenenib::core::FilePath> nibrc_lock()
{
    return nib_adapters::beside_local_settings("nibrc.lock");
}

// 節目の受け手は常に居る。--measure が無ければ何も積まない状態のまま（決定 2）。
// 計測の受け手を結んだ後の本体。合成ルートの adapter を作り、窓を回す。
// nibrc は置き場の名前を作るだけで、ファイルには触れない（読むのは最初の frame の後・ADR 0206）。
int run_measured(HINSTANCE instance, const std::vector<std::wstring> &given,
                 nenenib::adapters::win32::Win32TimingAdapter &timing)
{
    nenenib::adapters::win32::Win32AppearanceAdapter appearance;
    nenenib::adapters::win32::Win32ClipboardAdapter clipboard;
    nenenib::adapters::win32::Win32FileAdapter files;
    nenenib::adapters::win32::Win32CodePageAdapter code_pages;
    nenenib::adapters::win32::Win32SettingsAdapter settings(files, reclaimed_settings_paths());
    nib_adapters::Win32ThemeAdapter themes(files, nib_adapters::local_theme_directory());
    nib_adapters::Win32SessionAdapter session(files, nib_adapters::local_session_paths());
    nib_adapters::Win32HistoryAdapter history(files, nib_adapters::local_history_path());
    nib_adapters::Win32BookmarkAdapter bookmarks(files, nib_adapters::local_bookmark_path());
    nib_adapters::Win32FolderBookmarkAdapter folder_marks(files, local_folder_bookmark_path());
    nib_adapters::Win32WindowPlacementAdapter windows(files, local_window_placement_path());
    nenenib::ui::win32::DeviceWarmup warmup;
    nenenib::adapters::win32::Win32Worker worker;
    make_device_first(worker, warmup);
    nenenib::adapters::win32::Win32FolderAdapter folders(worker);
    nenenib::adapters::win32::Win32MarkdownAdapter markdown(worker);
    nenenib::ui::win32::BodyTextLayouts text_layouts;
    nenenib::ui::win32::SystemFontFamilies system_fonts;
    nenenib::adapters::win32::Win32FontCollationAdapter fonts(system_fonts);
    nib_adapters::Win32AutosaveAdapter autosave(worker, files, nib_adapters::local_autosave_root());
    nenenib::adapters::win32::Win32Bell bell;
    nib_adapters::Win32Clock wall_clock;
    nenenib::ui::win32::Win32Printer printer;
    nib_adapters::Win32ShellRegistration shell_registration(L"Software");
    nenenib::adapters::win32::Win32DocumentReader reads(worker, files, code_pages);
    nenenib::adapters::win32::Win32LanguageServer language_server({});
    nenenib::adapters::win32::Win32ImageAdapter images(worker);
    nenenib::adapters::win32::Win32StartListAdapter start_lists(worker, history, bookmarks);
    nib_adapters::Win32UiLanguage ui_language;
    nib_adapters::Win32ProjectSearchAdapter project_search(worker);
    nib_adapters::Win32PreviewAdapter previews(worker, code_pages);
    nib_adapters::Win32RevealAdapter reveal(worker);
    nib_adapters::Win32FileEntryAdapter file_entries(worker);
    nib_adapters::Win32SnippetAdapter snippets(worker, nib_adapters::local_snippet_directory());
    nib_adapters::Win32LinkOpenAdapter links(worker);
    nib_adapters::Win32LanguageRootAdapter language_roots(worker);
    nib_adapters::Win32LanguageServerSearch servers(worker, nib_adapters::system_search_places);
    nib_adapters::Win32FileStampAdapter stamps(worker);
    nib_adapters::Win32NibrcAdapter nibrc(files, nib_adapters::home_nibrc_places(), nibrc_lock());
    nib_adapters::Win32TypingSound typing_sound(worker, sound_source);
    nenenib::application::EditorController controller(
        nenenib::application::EditorPorts{appearance,     clipboard,      files,
                                          code_pages,     settings,       themes,
                                          session,        history,        folders,
                                          bookmarks,      folder_marks,   text_layouts,
                                          autosave,       fonts,          bell,
                                          markdown,       reads,          language_server,
                                          wall_clock,     printer,        shell_registration,
                                          images,         start_lists,    ui_language,
                                          project_search, previews,       reveal,
                                          links,          language_roots, servers,
                                          windows,        file_entries,   snippets,
                                          stamps,         nibrc,          typing_sound},
        nib_adapters::current_distribution(), sound_source.material(), initial_documents(given));
    const auto last_resort = last_resort_for(controller);
    return run_window(instance, controller,
                      {timing, text_layouts, warmup, clipboard, language_server}, folders, autosave,
                      markdown, reads, images, start_lists, project_search, previews, reveal, links,
                      language_roots, servers, file_entries, snippets, stamps, typing_sound);
}

int run(HINSTANCE instance)
{
    const std::vector<std::wstring> given = command_arguments();
    nenenib::adapters::win32::Win32TimingAdapter timing;
    bind_measure(timing, given);
    return run_measured(instance, given, timing);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    // COM はファイルダイアログのために 1 度だけ（ADR 0010 の決定 10）。窓と同じ 1 本のスレッド。
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
    {
        return report(nenenib::core::UiMessage::app_error_com_initialize);
    }
    const int code = run(instance);
    CoUninitialize();
    return code;
}
