// 窓の位置と大きさの記録（ADR 0199）。window.v1 を読むのは起動の 1 回（構築）と、閉じるときと
// 切り替えのときの読み直し、書くのは窓が閉じるときと切り替えのときだけ（静かな道では呼ばない・
// verify_quiet_paths）。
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

// window.v1 を読む 1 本（ADR 0199 の決定 1）。読めれば持っている値を読んだ値に替え、読めなければ
// 持っている値のまま（壊れたファイルは次の書きが正しい形で書き直す・決定 2）。呼ぶのは構築の後は
// 切り替えと閉じるときだけで、起動・開く・切り替え・保存・打鍵の道では呼ばない。
WindowMemory EditorController::reread_window_memory()
{
    const auto read = ports_.window_placement.read();
    if (read.has_value())
    {
        window_memory_ = read.value();
    }
    return window_memory_;
}

// 操作の一覧から。`:set restorewindow!` と同じく、ファイルの今の値を反転して書き、`:set` と同じ
// 文言で答える（ほかの窓が切り替えた後でも従う・ADR 0199 の 2026-12-06 の追補）。
void EditorController::accept(const ToggleRestoreWindow &)
{
    WindowMemory memory = reread_window_memory();
    memory.restore = !memory.restore;
    write_window_memory(memory);
    if (!state_.command_message().has_value())
    {
        state_ = state_.with_command_message(
            core::DisplayText::parse(memory.restore ? "restorewindow=on" : "restorewindow=off")
                .value());
    }
}

// 読む → restore だけ変える → 書く（ほかの窓が閉じて書いた記録を失わない）。
void EditorController::set_restore_window(bool restore)
{
    WindowMemory memory = reread_window_memory();
    memory.restore = restore;
    write_window_memory(memory);
}

// 切り替えた値を持ち、window.v1 へ書く。書けなければ 1 行知らせる。
void EditorController::write_window_memory(const WindowMemory &memory)
{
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
    if (!reread_window_memory().restore)
    {
        return;
    }
    static_cast<void>(ports_.window_placement.write(WindowMemory{true, placement}));
}
} // namespace nenenib::application
