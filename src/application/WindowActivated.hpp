#pragma once

namespace nenenib::application
{
// 窓が前面に戻った知らせ（#2226 の段 1）。ui が WM_ACTIVATE で前面になったときに送るだけで、
// controller が開いていて読み込み済みのエクスプローラーのフォルダを読み直す（届いていないフォルダ
// には重ねて頼まない）。使う人の操作ではない合図（is_signal の 1 本に載る）ので、歩き・知らせ・
// 変換・入力行・Vim の待ちの状態・記録・undo の単位を 1 つも動かさず、非アクティブの覚え
// （WindowDeactivated で真）も変えない。
struct WindowActivated
{
};
} // namespace nenenib::application
