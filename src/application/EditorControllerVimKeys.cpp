// Vim のモードで重なる 9 つの鍵の問いの面と、答えの効き目（ADR 0210・#2476）。面の状態
// vim_keys_question_ と「この起動で聞いた」印を読み書きするのはこの群だけ。どの鍵がどちらに効くかは
// core の鍵の表（OperationBindings の vim_windows の行）・windows_tab_shifts・ime_stance_of
// が決め、 ここは答えの値を渡すだけ。
#include "EditorController.hpp"

#include "AnswerVimKeys.hpp"
#include "CloseVimKeys.hpp"
#include "ContextMenu.hpp"
#include "ContextMenuMode.hpp"
#include "EditMode.hpp"
#include "EditorControllerDetail.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "FocusVimKeysAnswer.hpp"
#include "IndentShift.hpp"
#include "KeyMap.hpp"
#include "ScrollSettings.hpp"
#include "ScrollVimKeys.hpp"
#include "VimKeysChoice.hpp"
#include "VimKeysQuestion.hpp"
#include "VimMode.hpp"
#include "WindowsTab.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace nenenib::application
{
namespace
{
// 問いの面を開いたまま受ける意図（面の意図・使う人の操作でない意図・下の設定の面の送りの追従）。
[[nodiscard]] bool keeps_vim_keys_open(const EditorIntent &intent) noexcept
{
    return detail::is_vim_keys_intent(intent) || detail::not_user_operation(intent) ||
           std::holds_alternative<ScrollSettings>(intent);
}

// Tab の字下げの鍵の列（Vim の `>` `<` と同じ 1 本・ADR 0210 の決定 4）。
[[nodiscard]] std::string_view windows_tab_keys(core::VimMode mode, core::IndentShift shift)
{
    const bool line = mode == core::VimMode::normal;
    switch (shift)
    {
    case core::IndentShift::deeper:
        return line ? ">>" : ">";
    case core::IndentShift::shallower:
        return line ? "<<" : "<";
    }
    std::unreachable();
}
} // namespace

bool EditorController::vim_keys_question_open() const noexcept
{
    return vim_keys_question_.has_value();
}

const std::optional<VimKeysQuestion> &EditorController::vim_keys_question() const noexcept
{
    return vim_keys_question_;
}

bool EditorController::modal_open() const noexcept
{
    return settings_open() || vim_keys_question_open();
}

// engine が次の 1 字を待っている間（`f` `r` `"` `Ctrl-W` の後・イージーモーション・`map` の左辺の
// 途中）と、面に焦点がある間は、答えに依らず今までの鍵のまま（決定 2）。
core::VimKeysChoice EditorController::vim_keys_in_effect() const noexcept
{
    const auto &vim = state_.vim();
    if (state_.mode() != core::EditMode::vim || vim.input_wait.has_value() ||
        vim.easy_motion.has_value() || !state_.key_map_pending().empty() || explorer_focused())
    {
        return core::VimKeysChoice::vim;
    }
    return state_.settings().vim_keys;
}

// 通常モードから Vim のモードへ切り替わった直後に 1 回だけ（決定 5）。まだ答えていない人だけで、
// 1 回の起動で 1 回まで。起動と最初の frame の道はここを通らない。
void EditorController::ask_vim_keys()
{
    if (vim_keys_asked_ || state_.settings().vim_keys != core::VimKeysChoice::ask)
    {
        return;
    }
    vim_keys_asked_ = true;
    close_completion();
    drop_hover();
    vim_keys_question_ = VimKeysQuestion{core::VimKeysChoice::vim, false, 0};
}

void EditorController::open_vim_keys_list()
{
    vim_keys_question_ =
        VimKeysQuestion{core::vim_keys_in_force(state_.settings().vim_keys), true, 0};
}

// 答えはその場で効かせる。問いからなら続けて 1 回だけ書き、書けなければ設定の面と同じく 1 行
// 知らせて、効き目はこの起動の間だけ残す（決定 5）。設定の面からなら書くのは面を閉じるとき。
void EditorController::accept(const AnswerVimKeys &intent)
{
    if (!vim_keys_question_.has_value())
    {
        return;
    }
    const bool from_settings = vim_keys_question_.value().from_settings;
    vim_keys_question_.reset();
    auto settings = state_.settings();
    settings.vim_keys = core::vim_keys_in_force(intent.answer);
    if (!core::same_settings(settings, state_.settings()))
    {
        preview_settings(std::move(settings));
        if (!from_settings)
        {
            save_previewed_settings();
        }
    }
}

void EditorController::accept(const FocusVimKeysAnswer &intent)
{
    if (vim_keys_question_.has_value())
    {
        vim_keys_question_.value().focused = core::vim_keys_in_force(intent.answer);
    }
}

void EditorController::accept(const ScrollVimKeys &intent)
{
    if (vim_keys_question_.has_value())
    {
        vim_keys_question_.value().scroll = std::max(intent.top, 0);
    }
}

void EditorController::accept(const CloseVimKeys &)
{
    vim_keys_question_.reset();
}

// 入口の 1 か所（settle_before）。面が閉じられなくなる道を作らないよう、面が知らない使う人の操作が
// 来たら、答えずに閉じてからその意図を今までどおり写す。
void EditorController::close_vim_keys_before(const EditorIntent &intent)
{
    if (vim_keys_question_.has_value() && !keeps_vim_keys_open(intent))
    {
        vim_keys_question_.reset();
    }
}

// Windows の側に合わせた Vim のモードの切り取り・貼り付け・すべて選択は、メニューと F1 の一覧と同じ
// 鍵の列を流す（決定 3）。列の無い組（NORMAL の切り取り・INSERT の切り取りと貼り付け）は偽で、
// 今までの 1 本が受ける。
bool EditorController::ran_windows_operation(core::EditorOperation operation)
{
    const auto keys = state_.settings().vim_keys;
    if (state_.mode() != core::EditMode::vim || !core::follows_windows_keys(keys))
    {
        return false;
    }
    const auto listed = core::context_menu_vim_keys(operation, context_menu_mode(), keys);
    if (listed.empty())
    {
        return false;
    }
    run_operation_keys(operation, listed);
    return true;
}

bool EditorController::shifted_windows_tab(core::IndentShift shift)
{
    const auto mode = state_.vim().mode;
    if (state_.mode() != core::EditMode::vim ||
        !core::windows_tab_shifts(mode, vim_keys_in_effect()))
    {
        return false;
    }
    run_vim_notation(windows_tab_keys(mode, shift));
    return true;
}
} // namespace nenenib::application
