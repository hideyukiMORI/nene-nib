#pragma once

#include "DisplayForm.hpp"
#include "DisplayLanguage.hpp"

#include <windows.h>

namespace nenenib::ui::win32
{
// 巨大な行の文書を格子で表示するかを聞く（ADR 0140 の決定 2 と 2026-12-30 の追補）。入れ子の
// メッセージループを回す。Esc と × では閉じない。箱を出せなかったときは text。
[[nodiscard]] core::DisplayForm ask_display_form(HWND owner, const wchar_t *title,
                                                 core::DisplayLanguage language);
} // namespace nenenib::ui::win32
