#pragma once

#include "EditorOperation.hpp"
#include "KeyChord.hpp"
#include "UiMessage.hpp"

#include <optional>
#include <utility>

namespace nenenib::core
{
// 鍵の問いの面の表の 1 行（ADR 0210）。binding は鍵の表の vim_windows の行と同じ鍵と操作で、Tab と
// 日本語入力の 2 行は鍵の表の外（windows_tab_shifts と IME の構え）なので値なし。in_vim と
// in_windows は 2 つの列の文。
struct VimKeyRow
{
    std::optional<std::pair<KeyChord, EditorOperation>> binding;
    UiMessage in_vim;
    UiMessage in_windows;
};
} // namespace nenenib::core
