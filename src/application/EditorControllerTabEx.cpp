#include "EditorController.hpp"

#include "CloseTab.hpp"
#include "DisplayText.hpp"
#include "ExTabRequest.hpp"
#include "ExTabVerb.hpp"
#include "FilePath.hpp"
#include "NewTab.hpp"
#include "OpenedAs.hpp"
#include "SaveState.hpp"
#include "SwitchTab.hpp"
#include "TabDestination.hpp"
#include "TabJump.hpp"
#include "TabJumpDirection.hpp"
#include "TabMove.hpp"
#include "UnsavedTab.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::application
{
namespace
{
// 帯の位置の行き先の頼み。next / previous は数のまま（`:tabnext N` は N 番目・`:tabprevious N` は
// N 個戻る）、first は `:1tabnext`、last は本数の `:tabnext`。
[[nodiscard]] core::TabJump tab_jump_of(const core::ExTabRequest &request, std::size_t tab_count)
{
    switch (request.verb)
    {
    case core::ExTabVerb::previous:
        return core::TabJump{core::TabJumpDirection::backward, request.number};
    case core::ExTabVerb::first:
        return core::TabJump{core::TabJumpDirection::forward, std::size_t{1}};
    case core::ExTabVerb::last:
        return core::TabJump{core::TabJumpDirection::forward, tab_count};
    case core::ExTabVerb::next:
    case core::ExTabVerb::open:
    case core::ExTabVerb::close:
    case core::ExTabVerb::list:
    case core::ExTabVerb::only:
    case core::ExTabVerb::move:
    case core::ExTabVerb::delete_buffer:
        break;
    }
    return core::TabJump{core::TabJumpDirection::forward, request.number};
}
} // namespace

// 範囲の外の数は Vim の実測の文言（決定 4・5）。
void EditorController::switch_tab_by(const core::ExTabRequest &request)
{
    const auto destination = core::tab_destination(tab_jump_of(request, state_.tab_count()),
                                                   state_.active_tab(), state_.tab_count());
    if (!destination.has_value())
    {
        reject(core::DisplayText::parse("E475: Invalid argument: " +
                                        std::to_string(request.number.value_or(0)))
                   .value());
        return;
    }
    accept(SwitchTab{destination.value()});
}

// 名前つきは `:w {file}` と同じく解いて、一覧から開くのと同じ open_listed の 1 本（同じファイルの
// タブへ切り替える・何も書いていない無題に開く・右に足す・失敗は 1 行の知らせ）。解けない名前は
// そのまま渡し、読みの失敗として知らせる。
void EditorController::open_ex_tab(const std::optional<core::FilePath> &path)
{
    if (!path.has_value())
    {
        accept(NewTab{});
        return;
    }
    const auto target = ports_.files.resolve(path.value());
    open_listed(target.has_value() ? target.value() : path.value(), std::nullopt, OpenedAs::pinned);
}

// 閉じるのは × と同じ CloseTab の道（脇のタブなのでアクティブな文書は動かず、まだ読んでいない
// タブも読まない）。右から閉じるので、まだ見ていない位置はずれない。未保存のタブは `!` があっても
// 閉じない（Vim の `!` は変更のあるバッファを hidden にして残す・ADR 0057 の追補 5）。`!` の無い
// 形だけが E37 で知らせる。
void EditorController::close_other_tabs(bool forced)
{
    bool kept = false;
    std::size_t position = state_.tab_count();
    while (position > 0)
    {
        --position;
        if (position == state_.active_tab())
        {
            continue;
        }
        if (tab_unsaved(documents(), position))
        {
            kept = true;
            continue;
        }
        accept(CloseTab{position});
    }
    if (kept && !forced)
    {
        reject(core::DisplayText::parse("E37: No write since last change (add ! to override)")
                   .value());
    }
}

void EditorController::move_active_tab(const core::ExTabRequest &request)
{
    const auto &move = request.move;
    const auto destination =
        move.has_value() ? core::tab_moved_to(move.value(), state_.active_tab(), state_.tab_count())
                         : std::nullopt;
    if (!destination.has_value())
    {
        reject(core::DisplayText::parse("E475: Invalid argument: " + request.argument).value());
        return;
    }
    state_ = state_.with_tab_moved(destination.value());
    reveal_active_tab();
}

// 番号は帯の位置（1 始まり）。Nib にはバッファの番号が無いので、Vim の E89 の数の欄に帯の番号を
// 置く。最後の 1 本は窓を閉じず（Vim の `:bdelete` は空のバッファを残す）、無題の新しいタブに替える
// （閉じる道の最後の 1 本と同じ with_new_tab と with_closed）。
void EditorController::delete_active_buffer(bool forced)
{
    const std::size_t active = state_.active_tab();
    if (!forced && active_document_view().save_state == core::SaveState::modified)
    {
        reject(core::DisplayText::parse("E89: No write since last change for buffer " +
                                        std::to_string(active + 1) + " (add ! to override)")
                   .value());
        return;
    }
    if (state_.tab_count() > 1)
    {
        accept(CloseTab{active});
        return;
    }
    const auto closed = state_.document().path;
    leave_document();
    state_ = state_.with_new_tab().with_closed(active);
    enter_document();
    if (closed.has_value())
    {
        remember({closed.value()});
    }
}
} // namespace nenenib::application
