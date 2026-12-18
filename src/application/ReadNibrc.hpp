#pragma once

namespace nenenib::application
{
// 起動で `.nibrc` を 1 回読む合図（ADR 0206 の決定 3・#2373）。ui が EditorWindow の作成の終わり
// （最初の frame を描いた後・窓のループの前）に 1 回だけ送る。最初の frame が飛ばされた起動でも
// 同じ所で送るので、起動の途中に打った鍵は必ずこの後に流れる（FirstFramePresented には結ばない）。
// 中身は無く、使う人の操作ではない（is_signal）。
struct ReadNibrc
{
};
} // namespace nenenib::application
