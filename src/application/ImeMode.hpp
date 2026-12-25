#pragma once

#include "EditMode.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"

namespace nenenib::application
{
// IME の構えを決めるモードの側の材料（ADR 0061 の決定 1）。keys は Vim のモードで重なる鍵の答え
// （ADR 0210 の決定 3・書かなければ Vim の側）。公開 aggregate（CPP-003）。
struct ImeMode
{
    core::EditMode mode;
    core::VimMode vim_mode;
    core::VimKeysChoice keys = core::VimKeysChoice::vim;
};
} // namespace nenenib::application
