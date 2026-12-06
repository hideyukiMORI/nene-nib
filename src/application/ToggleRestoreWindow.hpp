#pragma once

namespace nenenib::application
{
// 「窓の位置と大きさを覚える」を反転する（ADR 0199 の決定 10・操作 toggle_restore_window）。
// 鍵なしで F1 の一覧から。`:set restorewindow!` と同じく window.v1 をその場で書く。
struct ToggleRestoreWindow
{
};
} // namespace nenenib::application
