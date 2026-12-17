#pragma once

namespace nenenib::application
{
// Zen を切り替える（ADR 0208 の決定 2・操作 toggle_zen）。鍵なしで F1 の一覧から。待ちの無い Esc を
// 2 回打ったときも controller が同じ操作を operation_request に立て、ui がこれを送る（決定 7）。
struct ToggleZen
{
};
} // namespace nenenib::application
