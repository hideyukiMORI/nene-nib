#pragma once

#include "ExAddressKind.hpp"

#include <cstddef>
#include <string_view>

namespace nenenib::core
{
// 番地が行でない命令の表の 1 行（#2343・CPP-012）。name は完全な形、shortest は Vim 9.1 の最短の
// 省略の長さ。
struct ExCommandAddress
{
    std::string_view name;
    std::size_t shortest;
    ExAddressKind kind;
};

// 範囲の後ろの命令 command（名前と引数）の番地の種類。表に無い名前と英字で始まらない命令は行。
[[nodiscard]] ExAddressKind ex_address_kind(std::string_view command) noexcept;
} // namespace nenenib::core
