#pragma once

#include "EditMode.hpp"
#include "VimKeysChoice.hpp"

#include <cstdint>
#include <utility>

namespace nenenib::core
{
// 割り当ての表の 1 行が効くモード（ADR 0078 の決定 3）。vim_windows は Vim のモードで、重なる鍵を
// Windows の側に合わせると答えたときだけ効く行（ADR 0210 の決定 1）。
enum class OperationModes : std::uint8_t
{
    ordinary,
    vim,
    both,
    vim_windows
};

// その行が今のモードと答えに効くか。
[[nodiscard]] constexpr bool modes_cover(OperationModes modes, EditMode mode,
                                         VimKeysChoice keys) noexcept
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
    }
    std::unreachable();
}
} // namespace nenenib::core
