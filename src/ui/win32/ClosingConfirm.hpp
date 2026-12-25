#pragma once

#include "ClosingHooks.hpp"
#include "LostTabEnd.hpp"

namespace nenenib::ui::win32
{
// 未保存のタブを閉じる前の確認（ADR 0010 の決定 10）。続けて閉じてよければ真。誤りが残った `.nibrc`
// には「保存する」の無い問い（nibrc_errors・D175 の (5)）を出す。
[[nodiscard]] bool confirm_closing_tab(const ClosingHooks &hooks);

// 描画を失った後の確認（ADR 0133 の決定 3）。取消は無く、保存するか捨てるまで聞き直す。誤りが残った
// `.nibrc` は先に自動退避へ残し、残せたときだけ聞かずに閉じる。残せなければ別の名前で保存できる問い
// （nibrc_errors_lost）を出す。
[[nodiscard]] LostTabEnd confirm_lost_rendering_tab(const ClosingHooks &hooks);
} // namespace nenenib::ui::win32
