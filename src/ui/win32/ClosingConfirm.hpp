#pragma once

#include "AutosaveId.hpp"
#include "ClosingHooks.hpp"
#include "EndSession.hpp"
#include "LostTabEnd.hpp"
#include "LostTabs.hpp"
#include "SessionEnd.hpp"
#include "WindowPlacement.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace nenenib::ui::win32
{
// 未保存のタブを閉じる前の確認（ADR 0010 の決定 10）。続けて閉じてよければ真。誤りが残った `.nibrc`
// には「保存する」の無い問い（nibrc_errors・D175 の (5)）を出す。
[[nodiscard]] bool confirm_closing_tab(const ClosingHooks &hooks);

// 描画を失った後の確認（ADR 0133 の決定 3）。取消は無く、保存するか捨てるまで聞き直す。誤りが残った
// `.nibrc` は先に自動退避へ残し、残せたときだけ聞かずに閉じる。残せなければ別の名前で保存できる問い
// （nibrc_errors_lost）を出す。
[[nodiscard]] LostTabEnd confirm_lost_rendering_tab(const ClosingHooks &hooks);

// 聞いたタブ tab の答え end を覚える（#2475 の再レビュー L2）。
void note_lost_tab(LostTabs &lost, LostTabEnd end, application::AutosaveId tab);

// 窓を壊す直前に送る意図。unsaved は未保存のタブが残っているか: 残っていれば使う人が「いいえ」と
// 答えて捨てたもの（ADR 0137 の決定 5）だが、残したタブがあれば捨てたことにしない。
[[nodiscard]] application::EndSession
leaving_session(application::SessionEnd reason, const LostTabs &lost, bool unsaved,
                std::optional<core::WindowPlacement> placement);

// 断られた `.nibrc` を別の名前で保存する箱に初めから入れる名前（#2475 の再レビュー L1）。元の名前の
// ままだと同じ断りに戻るので、頭の `.` を落として `.txt` を足す（`.nibrc` → `nibrc.txt`）。
[[nodiscard]] std::string elsewhere_file_name(std::string_view refused);
} // namespace nenenib::ui::win32
