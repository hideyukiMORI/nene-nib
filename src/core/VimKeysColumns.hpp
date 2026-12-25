#pragma once

#include <cstdint>

namespace nenenib::core
{
// 鍵の問いの面の中身の幅（物理画素・ADR 0210 の決定 6）。text は見出しと文と表の全部の幅、key は
// 鍵の列、meaning は Vim と Windows の 2 つの列のそれぞれ（同じ幅）、gap は列の間。
struct VimKeysColumns
{
    std::int32_t text;
    std::int32_t key;
    std::int32_t meaning;
    std::int32_t gap;
};
} // namespace nenenib::core
