#pragma once

#include <cstdint>

namespace nenenib::application
{
// 問いの面の表の送り（物理画素・ui が配置から求める・ADR 0210 の決定 6）。使う人の操作で、
// keeps_tab_walk にも begin_intent の表にも書かない。
struct ScrollVimKeys
{
    std::int32_t top;
};
} // namespace nenenib::application
