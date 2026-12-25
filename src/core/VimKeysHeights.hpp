#pragma once

#include <array>
#include <cstdint>

namespace nenenib::core
{
// 折り返した後の文の高さ（物理画素・painter が VimKeysColumns の幅で測る・ADR 0210 の決定 6）。
// rows は行ごとに 3 つの列のいちばん高い字の高さ。
struct VimKeysHeights
{
    std::int32_t title;
    std::int32_t description;
    std::int32_t header;
    std::array<std::int32_t, 9> rows;
    std::int32_t lost;
    std::int32_t escape;
};
} // namespace nenenib::core
