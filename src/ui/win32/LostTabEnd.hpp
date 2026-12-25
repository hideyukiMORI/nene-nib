#pragma once

namespace nenenib::ui::win32
{
// 描画を失った後の 1 タブの確認の終わり方（ADR 0133 の決定 3・ADR 0206 の 2026-12-25 の追補 8）。
enum class LostTabEnd
{
    // 保存した。
    saved,
    // 使う人が捨てると答えた（このタブの退避は残さない）。
    discarded,
    // 捨てたことにせず、自動退避に残して閉じる。
    kept,
};
} // namespace nenenib::ui::win32
