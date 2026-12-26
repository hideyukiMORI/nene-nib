#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"
#include "IndentForm.hpp"
#include "PaneDimension.hpp"
#include "PaneLayouts.hpp"
#include "PaneResize.hpp"
#include "PaneSizing.hpp"
#include "ResizePane.hpp"

#include "AutosaveId.hpp"
#include "BeginFind.hpp"
#include "BeginGoToLine.hpp"
#include "BeginReplace.hpp"
#include "CheckOutsideChanges.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "ClosePane.hpp"
#include "CloseTab.hpp"
#include "ClosingConfirm.hpp"
#include "ClosingHooks.hpp"
#include "CopyTabName.hpp"
#include "CycleFinderPreview.hpp"
#include "DeleteDirection.hpp"
#include "DeleteText.hpp"
#include "DeleteUnit.hpp"
#include "DiagnosticCommand.hpp"
#include "DocumentFormatKind.hpp"
#include "EditMode.hpp"
#include "ExpandAbbreviation.hpp"
#include "ExplorerRootChosen.hpp"
#include "FileDialog.hpp"
#include "FileDrop.hpp"
#include "FileFailure.hpp"
#include "FileFailureText.hpp"
#include "FontSizeAdjustment.hpp"
#include "InsertDateTime.hpp"
#include "LanguageQueryKind.hpp"
#include "Milestone.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenCustomization.hpp"
#include "OpenDisplayLanguageList.hpp"
#include "OpenDocument.hpp"
#include "OpenDocumentFormatList.hpp"
#include "OpenLanguageServerLog.hpp"
#include "OpenOperationList.hpp"
#include "OpenProjectSearch.hpp"
#include "OpenSnippetFolder.hpp"
#include "OperationTexts.hpp"
#include "OutsideStep.hpp"
#include "PrintDialog.hpp"
#include "PrintDocument.hpp"
#include "QueryLanguage.hpp"
#include "RefreshExplorer.hpp"
#include "RegisterShell.hpp"
#include "ReloadDocument.hpp"
#include "ReloadSnippets.hpp"
#include "RetabIndent.hpp"
#include "RevealTab.hpp"
#include "RunDiagnosticCommand.hpp"
#include "RunExplorerAction.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"
#include "SaveGuard.hpp"
#include "SaveIdentity.hpp"
#include "SaveQuestion.hpp"
#include "SaveState.hpp"
#include "SaveSubject.hpp"
#include "SearchHop.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SetPreviewPlacement.hpp"
#include "SettingsNotice.hpp"
#include "ShowVersion.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SweptTab.hpp"
#include "SwitchPane.hpp"
#include "SwitchTab.hpp"
#include "TabCommand.hpp"
#include "TabNamePart.hpp"
#include "TabSweep.hpp"
#include "TabSweepMove.hpp"
#include "TabSweepSide.hpp"
#include "TextEncoding.hpp"
#include "ToggleBookmark.hpp"
#include "ToggleComment.hpp"
#include "ToggleExplorer.hpp"
#include "ToggleRestoreWindow.hpp"
#include "ToggleRootBookmark.hpp"
#include "ToggleZen.hpp"
#include "UiMessage.hpp"
#include "UnregisterShell.hpp"
#include "UnsavedTab.hpp"
#include "VimSearchDirection.hpp"
#include "WideUiText.hpp"
#include "WrapAbbreviation.hpp"
#include "WslPlaces.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::ui::win32
{
using detail::product_name;
using detail::widen;

namespace
{
// 印刷のダイアログを出し、選んだ設定かダイアログの失敗を意図にする。取り消しは nullopt（何も送ら
// ない）。ダイアログは controller の apply の外で回す（ADR 0177 の決定 10）。
[[nodiscard]] std::optional<application::PrintDocument> print_intent(HWND owner)
{
    auto chosen = choose_printer(owner);
    if (!chosen)
    {
        return application::PrintDocument{std::unexpected(chosen.error())};
    }
    auto &pressed = chosen.value();
    if (!pressed.has_value())
    {
        return std::nullopt;
    }
    return application::PrintDocument{std::move(pressed).value()};
}
} // namespace

void EditorWindow::close_tab(std::size_t tab)
{
    // 未保存なら映してから確かめる。取り消しか保存の失敗なら閉じない（ADR 0056 の決定 6）。
    if (application::tab_unsaved(controller_.documents(), tab))
    {
        send(application::SwitchTab{tab});
        if (!confirm_discard())
        {
            return;
        }
    }
    send(application::CloseTab{tab});
}

void EditorWindow::finish_tab_sweep(std::optional<application::TabSweep> sweep)
{
    // その中の send は tab_sweep が空なので再入は 1 段で止まる。
    if (sweep.has_value() && window_ != nullptr)
    {
        close_tabs_beside(sweep.value());
    }
}

// 帯の順に 1 つずつ閉じる（ADR 0078 の追補 #1790 の決定 6）。次の一歩は application の
// tab_sweep_step が毎回決める。アクティブでない相手を先に名指しで閉じ（切り替えない・まだ読んで
// いないタブを読まない）、アクティブが相手なら最後に残すタブへ切り替えてから閉じる。切り替えが
// 成り立たなければ（裏で読んでいる・読めずに外れた。知らせは controller の 1
// 行）アクティブは閉じずに
// 止める。未保存のタブは見せて確かめてから戻り、取消・保存の失敗・窓が壊れた・閉じても本数が
// 減らなかったら、そこで止める（残りは閉じない・確かめたタブを見せたまま）。
void EditorWindow::close_tabs_beside(application::TabSweep sweep)
{
    bool going = true;
    while (going)
    {
        going = window_ != nullptr && sweep_step(sweep);
    }
}

// まとめて閉じる道の 1 歩。続けてよければ真。
bool EditorWindow::sweep_step(const application::TabSweep &sweep)
{
    const auto [move, position] =
        application::tab_sweep_step(controller_.tab_ids(), sweep, controller_.active_tab());
    switch (move)
    {
    case application::TabSweepMove::close:
        return close_swept_tab(position, controller_.tab_ids().at(controller_.active_tab()));
    case application::TabSweepMove::switch_to_keep:
        send(application::SwitchTab{position});
        return window_ != nullptr &&
               controller_.tab_ids().at(controller_.active_tab()) == sweep.keep;
    case application::TabSweepMove::done:
        return false;
    }
    std::unreachable();
}

// 帯の位置 tab のタブを閉じる。未保存なら見せて確かめてから。閉じて本数が減り、窓が残れば真。
bool EditorWindow::close_swept_tab(std::size_t tab, application::AutosaveId home)
{
    const std::size_t count = controller_.tab_ids().size();
    const application::AutosaveId closing = controller_.tab_ids().at(tab);
    if (application::tab_unsaved(controller_.documents(), tab) && !confirm_swept_tab(tab, home))
    {
        return false;
    }
    const auto position = application::tab_position(controller_.tab_ids(), closing);
    if (!position.has_value())
    {
        return false;
    }
    send(application::CloseTab{position.value()});
    return window_ != nullptr && controller_.tab_ids().size() < count;
}

bool EditorWindow::confirm_swept_tab(std::size_t tab, application::AutosaveId home)
{
    send(application::SwitchTab{tab});
    if (window_ == nullptr || !confirm_discard())
    {
        return false;
    }
    const auto back = application::tab_position(controller_.tab_ids(), home);
    if (back.has_value())
    {
        send(application::SwitchTab{back.value()});
    }
    return window_ != nullptr;
}

void EditorWindow::finish_display_question(bool question)
{
    if (question)
    {
        ask_display();
    }
}

// 開いた文書に格子表示を聞く（ADR 0140 の決定 2）。答えは必ず意図で返す: 「はい」は grid、
// 「いいえ」と問いを出せなかったとき（0）は text。答えが届くまで controller は本文の文字組みを
// 止めている。その中の send は印が立たないので再入は 1 段で止まる。
// 前後の節目は答えを待つ時間を計測器が開くの値から引くため（#689）。
void EditorWindow::ask_display()
{
    timing_.mark(core::Milestone::question_shown);
    // 格子表示の問いの文言（ADR 0140 の決定 2）は表の 1 行。
    const std::wstring question =
        wide_ui_text(core::UiMessage::dialog_giant_line_question, controller_.display_language());
    const int answer =
        MessageBoxW(window_, question.c_str(), product_name, MB_YESNO | MB_ICONQUESTION);
    timing_.mark(core::Milestone::question_answered);
    send(application::SelectDisplay{answer == IDYES ? core::DisplayForm::grid
                                                    : core::DisplayForm::text});
}

// 一覧から頼まれた操作は鍵と同じ run_operation へ。その中の send は operation_request が空なので
// 再入は 1 段で止まる（ADR 0078 の決定 8）。
void EditorWindow::finish_operation(std::optional<core::EditorOperation> operation_request)
{
    if (operation_request.has_value())
    {
        run_operation(operation_request.value());
    }
}

// frame を写し終えてから閉じる。窓を壊した後は古い frame で題名を上書きしない（ADR 0066）。
void EditorWindow::finish_tab_action(std::optional<std::size_t> close_request, bool closing)
{
    // :tabclose は × と同じ確認へ。その中の send は close_request が空なので再入は 1 段で止まる。
    if (close_request.has_value())
    {
        close_tab(close_request.value());
        return;
    }
    // Ex と通常のタブ操作が通る終了の 1 か所。確認は済んでいる。
    if (closing)
    {
        leave(application::SessionEnd::last_tab_closed);
    }
}

// checked は controller が未保存の無いのを確かめた後で、× と同じく exit_plan に従う（未保存が
// 無いので leave_now）。discarding（`:qa!`）は打った命令が「捨てる」の答えなので、確かめずに閉じ、
// 残る未保存は捨てたことにする（最後のタブの `:q!` が leave へ直に行くのと同じ・ADR 0133）。
void EditorWindow::finish_window_quit(std::optional<application::WindowQuit> quit)
{
    if (!quit.has_value())
    {
        return;
    }
    switch (quit.value())
    {
    case application::WindowQuit::checked:
        end_window(application::ExitCause::user_close, application::SessionEnd::window_closed);
        return;
    case application::WindowQuit::discarding:
        leave(application::SessionEnd::window_closed);
        return;
    }
    std::unreachable();
}

void EditorWindow::announce(const application::EditorDelivery &delivery)
{
    // 描画を失った後はステータスが描けないので、`.nibrc` の保存を断った理由も箱で見せる（#2472）。
    if (rendering_failed_ && delivery.nibrc_refused.has_value())
    {
        MessageBoxW(window_, widen(delivery.nibrc_refused.value().text()).c_str(), product_name,
                    MB_OK | MB_ICONWARNING);
    }
    if (!delivery.document.last_failure.has_value())
    {
        return;
    }
    const auto failure = delivery.document.last_failure.value();
    if (failure == application::FileFailure::unencodable && delivery.document.path.has_value())
    {
        offer_utf8(delivery.document.path.value());
        return;
    }
    // 失敗の理由は 1 行だけ出す。本文は変わらない（ADR 0010 の決定 9）。
    MessageBoxW(window_, file_failure_text(failure, controller_.display_language()).c_str(),
                product_name, MB_OK | MB_ICONWARNING);
}

void EditorWindow::announce_settings(const application::EditorDelivery &delivery)
{
    if (delivery.settings_failure.has_value())
    {
        MessageBoxW(
            window_,
            settings_notice(delivery.settings_failure.value(), controller_.display_language())
                .c_str(),
            product_name, MB_OK | MB_ICONWARNING);
    }
}

void EditorWindow::offer_utf8(const core::FilePath &path)
{
    const std::wstring question =
        wide_ui_text(core::UiMessage::dialog_unencodable_save_utf8, controller_.display_language());
    const int answer =
        MessageBoxW(window_, question.c_str(), product_name, MB_YESNO | MB_ICONWARNING);
    if (answer != IDYES)
    {
        return;
    }
    send(application::SaveDocument{path, core::TextEncoding::utf8});
}

void EditorWindow::open_document()
{
    // 開くは今の文書を置き換えないので確かめない（ADR 0056 の決定 5）。
    const auto chosen = choose_file_to_open(window_, controller_.display_language());
    if (!chosen.has_value())
    {
        return;
    }
    send(application::OpenDocument{chosen.value()});
}

void EditorWindow::open_dropped_files(WPARAM word)
{
    // 通知の modal loop に入る前に OS の転送メモリを解放する（ADR 0116）。
    const auto paths = take_dropped_files(std::bit_cast<HDROP>(word));
    end_selection_drag();
    for (const auto &path : paths)
    {
        if (window_ == nullptr)
        {
            break;
        }
        if (!path)
        {
            MessageBoxW(window_,
                        file_failure_text(path.error(), controller_.display_language()).c_str(),
                        product_name, MB_OK | MB_ICONWARNING);
            continue;
        }
        send(application::OpenDocument{path.value()});
    }
}

void EditorWindow::save_document()
{
    const auto delivery = controller_.delivery();
    if (!delivery.document.path.has_value())
    {
        save_document_as();
        return;
    }
    send(application::SaveDocument{delivery.document.path.value(), delivery.document.encoding});
}

void EditorWindow::save_document_as()
{
    static_cast<void>(save_chosen(std::nullopt, suggested_file_name()));
}

std::wstring EditorWindow::suggested_file_name() const
{
    const auto delivery = controller_.delivery();
    const auto &path = delivery.document.path;
    return path.has_value()
               ? widen(path.value().file_name())
               : wide_ui_text(core::UiMessage::default_file_name, controller_.display_language());
}

bool EditorWindow::save_chosen(std::optional<application::AutosaveId> answering,
                               const std::wstring &suggested)
{
    const auto delivery = controller_.delivery();
    const auto chosen = choose_file_to_save(window_, suggested, controller_.display_language());
    if (!chosen.has_value())
    {
        return false;
    }
    application::SaveDocument intent{chosen.value(), delivery.document.encoding};
    intent.answering = answering;
    send(intent);
    return true;
}

// 外の変更の問い（ADR 0202 の決定 6）。問いは立てた文書と止めた保存の意図を運ぶ（#2166 のレビュー
// m1）。名前は問いの保存の経路から出し、答えの意図には立てた文書を添える（間にタブが替わっていたら
// controller が何もしない）。上書きは止めた保存を確かめを飛ばす印つきで送り直す。すべてのタブを
// 書く道の問い（#2202）なら、取消でない答えの後に残りを書く続きを送る（取消なら残りも書かない）。
void EditorWindow::finish_outside_question(std::optional<application::OutsideQuestion> question)
{
    if (!question.has_value())
    {
        return;
    }
    const auto &asked = question.value();
    if (answer_outside_question(asked) && asked.rest.has_value())
    {
        send(asked.rest.value());
    }
}

bool EditorWindow::answer_outside_question(const application::OutsideQuestion &asked)
{
    const SaveQuestion shown = outside_question_shown(asked.change, closing_save_);
    const auto answer =
        ask_save(window_, product_name, shown,
                 SaveSubject{controller_.display_language(), asked.save.path.file_name()});
    switch (outside_step(shown, answer))
    {
    case OutsideStep::overwrite:
        send(outside_overwrite(asked));
        return true;
    case OutsideStep::save_elsewhere:
        return save_chosen(asked.document, suggested_file_name());
    case OutsideStep::reload:
        send(application::ReloadDocument{asked.document});
        return true;
    case OutsideStep::stay:
        return false;
    }
    std::unreachable();
}

bool EditorWindow::confirm_discard()
{
    // 確認の間に描画を失ったら、終わりは abandon が持つ（窓はもう壊れているかもしれない）。
    if (rendering_failed_)
    {
        return false;
    }
    return confirm_closing_tab(closing_hooks());
}

// 閉じる確認に渡す口。どれも見ているタブについて答える。
ClosingHooks EditorWindow::closing_hooks()
{
    return ClosingHooks{
        .saved = [this]
        { return controller_.delivery().document.save_state == core::SaveState::saved; },
        .save_refused = [this] { return controller_.nibrc_save_refused(); },
        .keep_draft = [this] { return controller_.keep_active_draft(); },
        .ask = [this](SaveQuestion question) { return ask_closing(question); },
        .save = [this] { save_while_closing(); },
        .save_elsewhere =
            [this]
        {
            const bool outer = std::exchange(closing_save_, true);
            // この口を通るのは保存を断られた `.nibrc` だけ（nibrc_errors_lost）。
            const auto &path = controller_.delivery().document.path;
            static_cast<void>(
                save_chosen(std::nullopt, path.has_value()
                                              ? widen(elsewhere_file_name(path.value().file_name()))
                                              : suggested_file_name()));
            closing_save_ = outer;
        }};
}

SaveAnswer EditorWindow::ask_closing(SaveQuestion question)
{
    const auto delivery = controller_.delivery();
    const auto &path = delivery.document.path;
    return ask_save(window_, product_name, question,
                    SaveSubject{controller_.display_language(),
                                path.has_value() ? path.value().file_name() : std::string_view{}});
}

// 閉じる確認の中の保存。外の変更の問いは読み直すを除いた形で聞く（ADR 0202 の決定 6）。
void EditorWindow::save_while_closing()
{
    const bool outer = std::exchange(closing_save_, true);
    save_document();
    closing_save_ = outer;
}

bool EditorWindow::confirm_lost_tab()
{
    const auto tab = controller_.tab_ids().at(controller_.active_tab());
    note_lost_tab(lost_tabs_, confirm_lost_rendering_tab(closing_hooks()), tab);
    return true;
}

bool EditorWindow::confirm_unsaved_tabs(bool (EditorWindow::*confirm)())
{
    std::size_t from = 0;
    for (auto next = application::next_unsaved_tab(controller_.documents(), from); next.has_value();
         next = application::next_unsaved_tab(controller_.documents(), from))
    {
        send(application::SwitchTab{next.value()});
        // 映す途中で窓が壊れたら（入れ子の終わりが済んだら）続けない。
        if (window_ == nullptr || !std::invoke(confirm, this))
        {
            return false;
        }
        from = next.value() + 1;
    }
    return window_ != nullptr;
}

namespace
{
// 操作の表の 1 行（ADR 0078 の追補 #1188）。行の型を足さず std::pair の別名で書く（CPP-011）。
using OperationRunner = std::pair<core::EditorOperation, void (EditorWindow::*)()>;

// 表の i 行目が i 番目の値を持ち、どの行も関数を指す（OperationTexts.cpp の texts_in_order と
// 同じ形）。表の大きさは operation_texts.size() なので、行の書き忘れは {open_file, nullptr} で
// 埋まってここが落とし、行が多すぎれば初期化子の数でコンパイルが落ちる。
template <std::size_t Size>
[[nodiscard]] consteval bool
runners_in_order(const std::array<OperationRunner, Size> &rows) noexcept
{
    for (std::size_t index = 0; index < rows.size(); ++index)
    {
        if (std::to_underlying(rows[index].first) != index || rows[index].second == nullptr)
        {
            return false;
        }
    }
    return true;
}
} // namespace

// 操作 → メンバ関数の表（ADR 0078 の追補 #1188）。行は EditorOperation の順。private の関数を指す
// ので、表は EditorWindow の static メンバの変数にする（関数の中に置くと 55 行で関数の長さの上限を
// 超えた・#1790）。操作を足すときは行を 1 つと小さなメンバ関数を 1 つ足す。ヘッダの宣言は static
// const、ここの定義は constexpr（定数式で読めるのは定義の後ろだけなので、static_assert は下の
// runner_of の中に置く）。
constexpr std::array<OperationRunner, core::operation_texts.size()> EditorWindow::operation_runners{
    {
        {core::EditorOperation::open_file, &EditorWindow::open_document},
        {core::EditorOperation::save, &EditorWindow::save_document},
        {core::EditorOperation::save_as, &EditorWindow::save_document_as},
        {core::EditorOperation::new_tab, &EditorWindow::run_new_tab},
        {core::EditorOperation::close_tab, &EditorWindow::run_close_tab},
        {core::EditorOperation::recent_tab, &EditorWindow::run_recent_tab},
        {core::EditorOperation::recent_tab_back, &EditorWindow::run_recent_tab_back},
        {core::EditorOperation::list_files, &EditorWindow::run_list_files},
        {core::EditorOperation::list_operations, &EditorWindow::run_list_operations},
        {core::EditorOperation::toggle_bookmark, &EditorWindow::run_toggle_bookmark},
        {core::EditorOperation::undo, &EditorWindow::run_undo},
        {core::EditorOperation::redo, &EditorWindow::run_redo},
        {core::EditorOperation::font_larger, &EditorWindow::run_font_larger},
        {core::EditorOperation::font_smaller, &EditorWindow::run_font_smaller},
        {core::EditorOperation::font_reset, &EditorWindow::run_font_reset},
        {core::EditorOperation::toggle_mode, &EditorWindow::toggle_mode},
        {core::EditorOperation::split_vertical, &EditorWindow::run_split_vertical},
        {core::EditorOperation::split_horizontal, &EditorWindow::run_split_horizontal},
        {core::EditorOperation::next_pane, &EditorWindow::run_next_pane},
        {core::EditorOperation::close_pane, &EditorWindow::run_close_pane},
        {core::EditorOperation::toggle_preview, &EditorWindow::run_toggle_preview},
        {core::EditorOperation::paste_plain, &EditorWindow::run_paste_plain},
        {core::EditorOperation::paste_html, &EditorWindow::run_paste_html},
        {core::EditorOperation::toggle_explorer, &EditorWindow::run_toggle_explorer},
        {core::EditorOperation::choose_explorer_root, &EditorWindow::choose_explorer_root},
        {core::EditorOperation::insert_date_time, &EditorWindow::run_insert_date_time},
        {core::EditorOperation::choose_encoding, &EditorWindow::run_choose_encoding},
        {core::EditorOperation::choose_line_ending, &EditorWindow::run_choose_line_ending},
        {core::EditorOperation::find, &EditorWindow::run_find},
        {core::EditorOperation::find_next, &EditorWindow::run_find_next},
        {core::EditorOperation::find_previous, &EditorWindow::run_find_previous},
        {core::EditorOperation::replace, &EditorWindow::run_replace},
        {core::EditorOperation::go_to_line, &EditorWindow::run_go_to_line},
        {core::EditorOperation::preview_full, &EditorWindow::run_preview_full},
        {core::EditorOperation::print, &EditorWindow::run_print},
        {core::EditorOperation::register_shell, &EditorWindow::run_register_shell},
        {core::EditorOperation::unregister_shell, &EditorWindow::run_unregister_shell},
        {core::EditorOperation::choose_language, &EditorWindow::run_choose_language},
        {core::EditorOperation::show_version, &EditorWindow::run_show_version},
        {core::EditorOperation::search_project, &EditorWindow::run_search_project},
        {core::EditorOperation::cut, &EditorWindow::run_cut},
        {core::EditorOperation::copy, &EditorWindow::run_copy},
        {core::EditorOperation::paste, &EditorWindow::run_paste},
        {core::EditorOperation::delete_selection, &EditorWindow::run_delete_selection},
        {core::EditorOperation::select_all, &EditorWindow::run_select_all},
        {core::EditorOperation::cycle_finder_preview, &EditorWindow::run_cycle_finder_preview},
        {core::EditorOperation::complete, &EditorWindow::run_complete},
        {core::EditorOperation::go_to_definition, &EditorWindow::run_go_to_definition},
        {core::EditorOperation::show_information, &EditorWindow::run_show_information},
        {core::EditorOperation::open_settings, &EditorWindow::run_open_settings},
        {core::EditorOperation::reveal_in_explorer, &EditorWindow::run_reveal_in_explorer},
        {core::EditorOperation::copy_path, &EditorWindow::run_copy_path},
        {core::EditorOperation::copy_file_name, &EditorWindow::run_copy_file_name},
        {core::EditorOperation::close_other_tabs, &EditorWindow::run_close_other_tabs},
        {core::EditorOperation::close_right_tabs, &EditorWindow::run_close_right_tabs},
        {core::EditorOperation::next_diagnostic, &EditorWindow::run_next_diagnostic},
        {core::EditorOperation::previous_diagnostic, &EditorWindow::run_previous_diagnostic},
        {core::EditorOperation::show_diagnostic, &EditorWindow::run_show_diagnostic},
        {core::EditorOperation::list_diagnostics, &EditorWindow::run_list_diagnostics},
        {core::EditorOperation::widen_pane, &EditorWindow::run_widen_pane},
        {core::EditorOperation::narrow_pane, &EditorWindow::run_narrow_pane},
        {core::EditorOperation::even_panes, &EditorWindow::run_even_panes},
        {core::EditorOperation::open_language_server_log,
         &EditorWindow::run_open_language_server_log},
        {core::EditorOperation::list_references, &EditorWindow::run_list_references},
        {core::EditorOperation::list_symbols, &EditorWindow::run_list_symbols},
        {core::EditorOperation::show_signature_help, &EditorWindow::run_show_signature_help},
        {core::EditorOperation::format_document, &EditorWindow::run_format_document},
        {core::EditorOperation::format_selection, &EditorWindow::run_format_selection},
        {core::EditorOperation::rename_symbol, &EditorWindow::run_rename_symbol},
        {core::EditorOperation::quick_fix, &EditorWindow::run_quick_fix},
        {core::EditorOperation::toggle_root_bookmark, &EditorWindow::run_toggle_root_bookmark},
        {core::EditorOperation::expand_abbreviation, &EditorWindow::run_expand_abbreviation},
        {core::EditorOperation::toggle_restore_window, &EditorWindow::run_toggle_restore_window},
        {core::EditorOperation::reload_document, &EditorWindow::run_reload_document},
        {core::EditorOperation::refresh_explorer, &EditorWindow::run_refresh_explorer},
        {core::EditorOperation::explorer_open, &EditorWindow::run_explorer_open},
        {core::EditorOperation::explorer_new_file, &EditorWindow::run_explorer_new_file},
        {core::EditorOperation::explorer_new_folder, &EditorWindow::run_explorer_new_folder},
        {core::EditorOperation::explorer_rename, &EditorWindow::run_explorer_rename},
        {core::EditorOperation::explorer_trash, &EditorWindow::run_explorer_trash},
        {core::EditorOperation::toggle_comment, &EditorWindow::run_toggle_comment},
        {core::EditorOperation::toggle_fullscreen, &EditorWindow::run_toggle_fullscreen},
        {core::EditorOperation::indent_to_spaces, &EditorWindow::run_indent_to_spaces},
        {core::EditorOperation::indent_to_tabs, &EditorWindow::run_indent_to_tabs},
        {core::EditorOperation::open_snippet_folder, &EditorWindow::run_open_snippet_folder},
        {core::EditorOperation::reload_snippets, &EditorWindow::run_reload_snippets},
        {core::EditorOperation::check_outside_changes, &EditorWindow::run_check_outside_changes},
        {core::EditorOperation::save_all, &EditorWindow::run_save_all},
        {core::EditorOperation::toggle_zen, &EditorWindow::run_toggle_zen},
        {core::EditorOperation::open_customization, &EditorWindow::run_open_customization},
        {core::EditorOperation::wrap_abbreviation, &EditorWindow::run_wrap_abbreviation},
    }};

EditorWindow::OperationFunction EditorWindow::runner_of(core::EditorOperation operation) noexcept
{
    static_assert(runners_in_order(operation_runners),
                  "operation runners follow the order of EditorOperation and point to a function");
    return operation_runners[std::to_underlying(operation)].second;
}

// 鍵と一覧が実行する唯一の口（ADR 0078 の決定 7）。中身は今ある ui の関数と意図をそのまま使い、
// controller に操作ごとの分岐を書かない。操作ごとの関数は runner_of の表が引く（追補 #1188）。
void EditorWindow::run_operation(core::EditorOperation operation)
{
    (this->*runner_of(operation))();
}

// タブの操作（ADR 0056 / 0058 / 0078）。
void EditorWindow::run_new_tab()
{
    run_tab_command(core::TabCommand::open);
}

void EditorWindow::run_close_tab()
{
    run_tab_command(core::TabCommand::close);
}

void EditorWindow::run_recent_tab()
{
    walk_recent_tab(core::TabCommand::next);
}

void EditorWindow::run_recent_tab_back()
{
    walk_recent_tab(core::TabCommand::previous);
}

// 意図を 1 つ送るだけの操作（一覧・ブックマークと、検索・置換・行へ移動）。検索の 5 つは
// どちらのモードで何をするかを controller が決める（Vim は `/` `:` `n` `N` の前置き・
// ADR 0174 の決定 1・2）。置換の 2 段は controller の BeginReplace が開く。
void EditorWindow::run_list_files()
{
    send(application::OpenCommandPalette{});
}

void EditorWindow::run_list_operations()
{
    send(application::OpenOperationList{});
}

void EditorWindow::run_toggle_bookmark()
{
    send(application::ToggleBookmark{});
}

// 今のフォルダのブックマーク（#1978 の段 R1・ADR 0198 の決定 3）。root が空かは controller が
// 決める。
void EditorWindow::run_toggle_root_bookmark()
{
    send(application::ToggleRootBookmark{});
}

// 窓の位置と大きさを覚えるか（#2108・ADR 0199 の決定 10）。`:set restorewindow!` と同じ。
void EditorWindow::run_toggle_restore_window()
{
    send(application::ToggleRestoreWindow{});
}

// 読み直す（#2166・ADR 0202 の決定 5・6）。未保存の変更があれば先に聞く（保存の問いではないので
// MessageBox の はい／いいえ・offer_utf8 と同じ流儀）。読み直しは undo の 1 歩で戻せる。
void EditorWindow::run_reload_document()
{
    if (controller_.delivery().document.save_state == core::SaveState::modified)
    {
        const std::wstring question = wide_ui_text(core::UiMessage::dialog_reload_discard_question,
                                                   controller_.display_language());
        if (MessageBoxW(window_, question.c_str(), product_name, MB_YESNO | MB_ICONWARNING) !=
            IDYES)
        {
            return;
        }
    }
    send(application::ReloadDocument{});
}

// エクスプローラーを読み直す（#2226 の段 1）。読むフォルダは controller が決める。
void EditorWindow::run_refresh_explorer()
{
    send(application::RefreshExplorer{});
}

// エクスプローラーのファイル操作（#1014・ADR 0204 の決定 4）。対象と場所は controller が決める。
void EditorWindow::run_explorer_open()
{
    send(application::RunExplorerAction{application::ExplorerAction::open});
}

void EditorWindow::run_explorer_new_file()
{
    send(application::RunExplorerAction{application::ExplorerAction::new_file});
}

void EditorWindow::run_explorer_new_folder()
{
    send(application::RunExplorerAction{application::ExplorerAction::new_folder});
}

void EditorWindow::run_explorer_rename()
{
    send(application::RunExplorerAction{application::ExplorerAction::rename});
}

void EditorWindow::run_explorer_trash()
{
    send(application::RunExplorerAction{application::ExplorerAction::trash});
}

// 行コメントの切り替え（#2150・ADR 0165 の追補 A4）。対象の行は controller が決める。
void EditorWindow::run_toggle_comment()
{
    send(application::ToggleComment{});
}

// 全画面表示の切り替え（#2234・ADR 0199 の 2026-12-10 の追補）。窓の大きさが変われば WM_SIZE が
// 本文の寸法を送り直す（resize）。controller には送らない（窓の状態）。
void EditorWindow::run_toggle_fullscreen()
{
    fullscreen_.toggle(window_);
}

// 字下げを空白にする・Tab にする（#2231）。行の選び方と知らせは controller が決める。
void EditorWindow::run_indent_to_spaces()
{
    send(application::RetabIndent{core::IndentForm::spaces});
}

void EditorWindow::run_indent_to_tabs()
{
    send(application::RetabIndent{core::IndentForm::tabs});
}

// スニペットのフォルダを開く・読み直す（#2264・ADR 0205）。置き場と読みは controller と adapter。
void EditorWindow::run_open_snippet_folder()
{
    send(application::OpenSnippetFolder{});
}

void EditorWindow::run_reload_snippets()
{
    send(application::ReloadSnippets{});
}

// 外の変更を確かめる（#2327・ADR 0202 の決定 8・`:checktime` と同じ）。確かめるタブは controller。
void EditorWindow::run_check_outside_changes()
{
    send(application::CheckOutsideChanges{});
}

// すべて保存（#2202・`:wa` と同じ 1 本）。書くタブと知らせは controller。
void EditorWindow::run_save_all()
{
    send(application::SaveEveryTab{});
}

// Zen の出入り（#2322・ADR 0208 の決定 2）。一覧の行と、待ちの無い Esc の 2 回目（controller が
// operation_request に立てる・決定 7）の両方がここへ来る。本文の幅と行数が変わるので、意図の後に
// 寸法を送り直す（帯・ステータスバーの高さの所は Zen でも同じ・決定 4）。
void EditorWindow::run_toggle_zen()
{
    send(application::ToggleZen{});
    send(body_view());
}

// カスタマイズを開く（#2443・ADR 0206）。どれを開くかは controller が決める。
void EditorWindow::run_open_customization()
{
    send(application::OpenCustomization{});
}

void EditorWindow::run_find()
{
    send(application::BeginFind{});
}

void EditorWindow::run_find_next()
{
    send(application::SearchHop{core::VimSearchDirection::forward});
}

void EditorWindow::run_find_previous()
{
    send(application::SearchHop{core::VimSearchDirection::backward});
}

void EditorWindow::run_replace()
{
    send(application::BeginReplace{});
}

void EditorWindow::run_go_to_line()
{
    send(application::BeginGoToLine{});
}

// 元に戻す・やり直すと貼り付けの 2 つ（ADR 0157 の決定 2・3）。貼り付けは Ctrl+V と同じ意図
// ClipboardAction の値を変えるだけで、Vim の NORMAL / VISUAL で何もしないのは controller が決める。
void EditorWindow::run_undo()
{
    send_history(core::HistoryDirection::undo);
}

void EditorWindow::run_redo()
{
    send_history(core::HistoryDirection::redo);
}

void EditorWindow::run_paste_plain()
{
    send(application::ClipboardAction{application::ClipboardOperation::paste_plain});
}

void EditorWindow::run_paste_html()
{
    send(application::ClipboardAction{application::ClipboardOperation::paste_html});
}

// 文字の大きさの 3 つ。変換中は送らないのは adjust_font が守る。
void EditorWindow::run_font_larger()
{
    adjust_font(core::FontSizeAdjustment::increase);
}

void EditorWindow::run_font_smaller()
{
    adjust_font(core::FontSizeAdjustment::decrease);
}

void EditorWindow::run_font_reset()
{
    adjust_font(core::FontSizeAdjustment::reset);
}

// 枠の操作（ADR 0148 の決定 6）。本文の行数と幅は deliver が配置の変わり目で送り直す
// （follow_split）。Markdown のプレビューは枠に置くので、枠の操作に並べる（ADR 0155 の決定 3）。
// エクスプローラーは本文の枠を縮める左の面（ADR 0162 の決定 4・7）で、本文の行数と幅は deliver が
// 面の出し入れの変わり目で送り直す（follow_explorer）。
void EditorWindow::run_split_vertical()
{
    send(application::SplitPane{core::SplitLayout::vertical});
}

void EditorWindow::run_split_horizontal()
{
    send(application::SplitPane{core::SplitLayout::horizontal});
}

void EditorWindow::run_next_pane()
{
    send(application::SwitchPane{});
}

// 枠を閉じるのは操作中の枠（`:q` と `Ctrl-w c` と同じ向き・ADR 0148 の決定 5）で、1 枠ではどちらも
// 何もしない。プレビューの枠へは移れないので、プレビューだけを閉じる（ADR 0155）。
void EditorWindow::run_close_pane()
{
    if (!previewing())
    {
        send(application::SwitchPane{});
    }
    send(application::ClosePane{});
}

// 枠の大きさ（ADR 0148 の 2026-11-22 の追補の決定 4）。分割の向きに設定の `pane_resize_step` の升
// （既定 5・2026-11-23 の追補・#1972）。1 枠では controller が何もしない。
void EditorWindow::run_widen_pane()
{
    resize_operated_pane(core::PaneResize::grow);
}

void EditorWindow::run_narrow_pane()
{
    resize_operated_pane(core::PaneResize::shrink);
}

void EditorWindow::run_even_panes()
{
    resize_operated_pane(core::PaneResize::even);
}

void EditorWindow::resize_operated_pane(core::PaneResize resize)
{
    // 1 回分は設定の `pane_resize_step`（既定 5 升・#1972）。
    const auto dimension = core::split_dimension(controller_.split().layout);
    send(application::ResizePane{core::PaneSizing{
        resize, dimension.value_or(core::PaneDimension::width), controller_.pane_resize_step()}});
}

void EditorWindow::run_toggle_preview()
{
    send(application::TogglePreview{});
}

// 全面の見せ方の遷移は controller の 1 本（ADR 0155 の改訂 16）で、Esc で前の見せ方へ戻る。
void EditorWindow::run_preview_full()
{
    send(application::SetPreviewPlacement{application::PreviewPlacement::full});
}

void EditorWindow::run_toggle_explorer()
{
    send(application::ToggleExplorer{});
}

// 文書への操作。開く・保存は open_document / save_document / save_document_as を表が直に引く。
// 日時の挿入で何を入れるか・入れずに知らせるかは controller の 1 か所が決める
// （ADR 0175 の決定 3）。
void EditorWindow::run_insert_date_time()
{
    send(application::InsertDateTime{});
}

// Emmet の省略記法の展開（#2138・ADR 0201 の決定 6）。断る理由と知らせは controller が決める。
void EditorWindow::run_expand_abbreviation()
{
    send(application::ExpandAbbreviation{application::OperationOrigin::list});
}

// Emmet で包む（#2473）。包めない理由と入力行は controller が決める。
void EditorWindow::run_wrap_abbreviation()
{
    send(application::WrapAbbreviation{});
}

// 保存の形の面はステータスバーのクリックと同じ意図（ADR 0010 の追補 #1049 の決定 2）。
void EditorWindow::run_choose_encoding()
{
    send(application::OpenDocumentFormatList{core::DocumentFormatKind::encoding});
}

void EditorWindow::run_choose_line_ending()
{
    send(application::OpenDocumentFormatList{core::DocumentFormatKind::line_ending});
}

// 本文と字体を写して印刷の port を呼ぶか・知らせるかは controller の 1 か所が決める
// （ADR 0177 の決定 1・2）。先に ui がダイアログを出し、選んだ設定を意図に載せる（決定 10・Vim の
// `:hardcopy` も controller の operation_request からここへ来る）。取り消しは何も送らない。
void EditorWindow::run_print()
{
    if (auto intent = print_intent(window_); intent.has_value())
    {
        send(std::move(intent).value());
    }
}

// エクスプローラーへの登録の 2 つ（ADR 0178 の決定 3）。書く・消す・知らせるは controller の
// 1 か所が決める。
void EditorWindow::run_register_shell()
{
    send(application::RegisterShell{});
}

void EditorWindow::run_unregister_shell()
{
    send(application::UnregisterShell{});
}

// 表示言語を選ぶ（ADR 0123 の追補 2026-11-13 の決定 8）。候補の面は controller が開く。
void EditorWindow::run_choose_language()
{
    send(application::OpenDisplayLanguageList{});
}

// バージョン情報（施主決定 D90）。1 行の知らせは controller が作る。場所は文字だけで、開かない。
void EditorWindow::run_show_version()
{
    send(application::ShowVersion{});
}

// プロジェクトの全文検索の面（ADR 0167 の決定 1）。開き方は controller が決める。
void EditorWindow::run_search_project()
{
    send(application::OpenProjectSearch{});
}

// 探して見る面のプレビュー欄の置き方を次へ（ADR 0189 の決定 3）。順と覚えるのは controller。
void EditorWindow::run_cycle_finder_preview()
{
    send(application::CycleFinderPreview{});
}

// 言語サーバーへの問い（ADR 0190 の決定 8）。出せるか・答えをどう使うかは controller が決める。
void EditorWindow::run_go_to_definition()
{
    send(application::QueryLanguage{core::LanguageQueryKind::definition});
}

void EditorWindow::run_show_information()
{
    send(application::QueryLanguage{core::LanguageQueryKind::hover});
}

// タブの 5 つ（ADR 0078 の追補 #1790）。F1 の一覧からはアクティブなタブに効く。写すのと
// エクスプローラーは controller の意図、まとめて閉じるのはタブのメニューと同じ close_tabs_beside。
void EditorWindow::run_reveal_in_explorer()
{
    send(application::RevealTab{});
}

void EditorWindow::run_copy_path()
{
    send(application::CopyTabName{application::TabNamePart::path});
}

void EditorWindow::run_copy_file_name()
{
    send(application::CopyTabName{application::TabNamePart::file_name});
}

void EditorWindow::run_close_other_tabs()
{
    close_tabs_beside(application::TabSweep{controller_.tab_ids().at(controller_.active_tab()),
                                            application::TabSweepSide::others});
}

void EditorWindow::run_close_right_tabs()
{
    close_tabs_beside(application::TabSweep{controller_.tab_ids().at(controller_.active_tab()),
                                            application::TabSweepSide::right});
}

// 診断の 4 つ（#1939）。跳ぶ・札・一覧はどれも controller が文書の値の診断から決める。
void EditorWindow::run_next_diagnostic()
{
    send(application::RunDiagnosticCommand{core::DiagnosticCommand::next});
}

void EditorWindow::run_previous_diagnostic()
{
    send(application::RunDiagnosticCommand{core::DiagnosticCommand::previous});
}

void EditorWindow::run_show_diagnostic()
{
    send(application::RunDiagnosticCommand{core::DiagnosticCommand::show});
}

void EditorWindow::run_list_diagnostics()
{
    send(application::RunDiagnosticCommand{core::DiagnosticCommand::list});
}

// 言語サーバーの記録（ADR 0160 の 2026-11-22 の追補・`:LspLog` と同じ）。開くかは controller
// が決める。
void EditorWindow::run_open_language_server_log()
{
    send(application::OpenLanguageServerLog{});
}

// 参照の一覧（#1947・ADR 0191 の決定 4）。Vim の `grr` と同じ問い。
void EditorWindow::run_list_references()
{
    send(application::QueryLanguage{core::LanguageQueryKind::references});
}

// 記号の一覧（#1955・ADR 0191 の決定 5）。Vim の `gO` と同じ問い。
void EditorWindow::run_list_symbols()
{
    send(application::QueryLanguage{core::LanguageQueryKind::symbols});
}

// 引数の情報を表示（#1959・ADR 0191 の決定 6）。
void EditorWindow::run_show_signature_help()
{
    send(application::QueryLanguage{core::LanguageQueryKind::signature_help});
}

// 文書を整形・選択範囲を整形（#1993・ADR 0191 の決定 7）。
void EditorWindow::run_format_document()
{
    send(application::QueryLanguage{core::LanguageQueryKind::format_document});
}

void EditorWindow::run_format_selection()
{
    send(application::QueryLanguage{core::LanguageQueryKind::format_selection});
}

// 名前を変更（#2004・ADR 0194 の決定 7）。新しい名前は入力行で聞く。
void EditorWindow::run_rename_symbol()
{
    send(application::QueryLanguage{core::LanguageQueryKind::rename});
}

// クイックフィックス（#2005・ADR 0194 の決定 8）。答えは Ctrl+P の一覧の記号 `=` に出る。
void EditorWindow::run_quick_fix()
{
    send(application::QueryLanguage{core::LanguageQueryKind::code_action});
}

// 操作「ルートのフォルダを選ぶ」（ADR 0162 の決定 7）。FOS_PICKFOLDERS のダイアログで選んだ
// フォルダを意図にする。取り消しは何も送らない。WSL が入っていれば、ディストリごとの場所を箱の
// 左の一覧に足す（追補 #1450）。一覧が読めなければ足さずに出す（知らせない）。
void EditorWindow::choose_explorer_root()
{
    const auto listed = wsl_.distributions();
    const auto places =
        listed.has_value() ? core::wsl_places(listed.value()) : std::vector<std::string>{};
    auto folder = choose_folder(window_, places);
    if (folder.has_value())
    {
        send(application::ExplorerRootChosen{std::move(folder).value()});
    }
}

// 保存の失敗の知らせは deliver が AdjustFontSize の後に出す。変換中は送らない（今の鍵と同じ）。
void EditorWindow::adjust_font(core::FontSizeAdjustment adjustment)
{
    if (!controller_.is_composing())
    {
        send(application::AdjustFontSize{adjustment, 1});
    }
}

// ステータスバーのトグルのクリックと同じ意図で、いまの反対を選ぶ。鍵（Ctrl+Shift+Space・D61）も
// 一覧もここを通る。変換中は送らない（IME の変換中は効かない・文字の大きさの鍵と同じ守り）。
void EditorWindow::toggle_mode()
{
    if (controller_.is_composing())
    {
        return;
    }
    switch (mode_)
    {
    case core::EditMode::ordinary:
        send(application::SelectEditMode{core::EditMode::vim});
        return;
    case core::EditMode::vim:
        send(application::SelectEditMode{core::EditMode::ordinary});
        return;
    }
    std::unreachable();
}
// 切り取り・コピー・貼り付け・削除・すべて選択（ADR 0078 の追補 #1051）。鍵（Ctrl+X / C / V・
// Delete・Ctrl+A）と一覧と本文の右クリックのメニューが同じ意図を送る。何が起きるかはモードごとに
// controller が決める。
void EditorWindow::run_cut()
{
    send(application::ClipboardAction{application::ClipboardOperation::cut});
}

void EditorWindow::run_copy()
{
    send(application::ClipboardAction{application::ClipboardOperation::copy});
}

void EditorWindow::run_paste()
{
    send(application::ClipboardAction{application::ClipboardOperation::paste});
}

// 選択があれば選択を、無ければ右の 1 文字を消す（Delete の鍵と同じ意図）。メニューは選択の無い
// ときに薄く出して選ばせない。
void EditorWindow::run_delete_selection()
{
    send(application::DeleteText{core::DeleteDirection::forward, core::DeleteUnit::character});
}

void EditorWindow::run_select_all()
{
    send(application::SelectAll{});
}
} // namespace nenenib::ui::win32
