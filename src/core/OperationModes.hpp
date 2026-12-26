#pragma once

#include "EditMode.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"

#include <cstdint>
#include <utility>

namespace nenenib::core
{
// 割り当ての表の 1 行が効くモード（ADR 0078 の決定 3）。vim_windows は Vim のモードで、重なる鍵を
// Windows の側に合わせると答えたときだけ効く行（ADR 0210 の決定 1）。vim_windows_insert はその中の
// INSERT だけで効く行（D189・ADR 0210 の 2026-12-27 の追補）。
enum class OperationModes : std::uint8_t
{
    ordinary,
    vim,
    both,
    vim_windows,
    vim_windows_insert
};

// その行が今のモードと答えに効くか。vim は Vim のモードの中のモード（通常モードでは読まない）。
[[nodiscard]] constexpr bool modes_cover(OperationModes modes, EditMode mode, VimKeysChoice keys,
                                         VimMode vim) noexcept
{
    switch (modes)
    {
    case OperationModes::ordinary:
        return mode == EditMode::ordinary;
    case OperationModes::vim:
        return mode == EditMode::vim;
    case OperationModes::both:
        return true;
    case OperationModes::vim_windows:
        return mode == EditMode::vim && follows_windows_keys(keys);
    case OperationModes::vim_windows_insert:
        return mode == EditMode::vim && follows_windows_keys(keys) && vim == VimMode::insert;
    }
    std::unreachable();
}
} // namespace nenenib::core
