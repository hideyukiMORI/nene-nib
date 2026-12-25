#pragma once

#include "DisplayLanguage.hpp"
#include "EditorOperation.hpp"
#include "KeyChord.hpp"
#include "OperationKey.hpp"
#include "UiMessage.hpp"
#include "VimKeyRow.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::core
{
// Vim と Windows で動きが違う 9 つの鍵（D162・ADR 0210）。問いの面の表の正本で、鍵の表の
// vim_windows の行と 1 対 1 に合うことは試験が縛る。
inline constexpr std::array<VimKeyRow, 9> vim_key_rows{{
    {std::pair{KeyChord{true, false, OperationKey::x}, EditorOperation::cut},
     UiMessage::vim_keys_cut_vim, UiMessage::vim_keys_cut_windows},
    {std::pair{KeyChord{true, false, OperationKey::v}, EditorOperation::paste},
     UiMessage::vim_keys_paste_vim, UiMessage::vim_keys_paste_windows},
    {std::pair{KeyChord{true, false, OperationKey::a}, EditorOperation::select_all},
     UiMessage::vim_keys_all_vim, UiMessage::vim_keys_all_windows},
    {std::pair{KeyChord{true, false, OperationKey::y}, EditorOperation::redo},
     UiMessage::vim_keys_redo_vim, UiMessage::vim_keys_redo_windows},
    {std::pair{KeyChord{true, false, OperationKey::f}, EditorOperation::find},
     UiMessage::vim_keys_find_vim, UiMessage::vim_keys_find_windows},
    {std::pair{KeyChord{true, false, OperationKey::o}, EditorOperation::open_file},
     UiMessage::vim_keys_open_vim, UiMessage::vim_keys_open_windows},
    {std::pair{KeyChord{true, false, OperationKey::w}, EditorOperation::close_tab},
     UiMessage::vim_keys_close_vim, UiMessage::vim_keys_close_windows},
    {std::nullopt, UiMessage::vim_keys_tab_vim, UiMessage::vim_keys_tab_windows},
    {std::nullopt, UiMessage::vim_keys_ime_vim, UiMessage::vim_keys_ime_windows},
}};

// 行の左の列の字。鍵は key_chord_label（訳さない）、日本語入力だけが訳す名前。
[[nodiscard]] std::string vim_key_label(std::size_t row, DisplayLanguage language);
} // namespace nenenib::core
