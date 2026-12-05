// 窓の位置と大きさの記録（ADR 0199）。window.v1 を読むのは構築の 1 回と切り替えのとき、書くのは
// 窓が閉じるときと切り替えのときだけ（静かな道では呼ばない・verify_quiet_paths）。
#include "EditorController.hpp"

#include "DisplayText.hpp"
#include "UiMessage.hpp"
#include "WindowFit.hpp"

#include <optional>

namespace nenenib::application
{
std::optional<core::WindowPlacement> EditorController::window_placement() const noexcept
{
    if (!window_memory_.restore)
    {
        return std::nullopt;
    }
    return window_memory_.placement;
}

// 操作の一覧から。`:set restorewindow!` と同じく今の値を反転して書き、`:set` と同じ文言で答える。
void EditorController::accept(const ToggleRestoreWindow &)
{
    const bool restore = !window_memory_.restore;
    set_restore_window(restore);
    if (!state_.command_message().has_value())
    {
        state_ = state_.with_command_message(
            core::DisplayText::parse(restore ? "restorewindow=on" : "restorewindow=off").value());
    }
}

// 読む → restore だけ変える → 書く（ほかの窓が閉じて書いた記録を失わない）。読めなければ持って
// いる記録のまま書き直す（壊れたファイルは正しい形で書き直す・決定 2）。
void EditorController::set_restore_window(bool restore)
{
    const auto read = ports_.window_placement.read();
    WindowMemory memory = read.value_or(window_memory_);
    memory.restore = restore;
    window_memory_ = memory;
    if (!ports_.window_placement.write(memory))
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::settings_unsaved));
    }
}

// 覚えるかはファイルの今の値で決める（ほかの窓が切り替えた後でも従う）。読めなければ自分の値。
// 形として妥当でない記録（最小化の途中で読めた 0 の幅など）は書かず、前の記録を残す。
void EditorController::remember_window(const std::optional<core::WindowPlacement> &placement)
{
    if (!placement.has_value() || !core::window_placement_valid(placement.value()))
    {
        return;
    }
    const auto read = ports_.window_placement.read();
    const bool restore = read.has_value() ? read.value().restore : window_memory_.restore;
    if (!restore)
    {
        return;
    }
    static_cast<void>(ports_.window_placement.write(WindowMemory{true, placement}));
}
} // namespace nenenib::application
