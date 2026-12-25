#pragma once

#include <cstdint>

namespace nenenib::core
{
// 鍵の問いの面の部品（ADR 0210）。outside はカードの外の幕、card は押しても何も起きない地。
enum class VimKeysPart : std::uint8_t
{
    outside,
    card,
    close,
    vim_button,
    windows_button
};
} // namespace nenenib::core
