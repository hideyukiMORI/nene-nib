#pragma once

#include "VimKeysChoice.hpp"

#include <cstdint>

namespace nenenib::application
{
// 開いている問いの面（ADR 0210・controller が持ち、frame がそのまま運ぶ）。focused は Enter で
// 押されるボタン（vim か windows）、from_settings は設定の面の「一覧」の行から開いたか（閉じると
// 設定へ戻り、書くのは設定の面を閉じるとき）、scroll は表の送り（物理画素）。
struct VimKeysQuestion
{
    core::VimKeysChoice focused;
    bool from_settings;
    std::int32_t scroll;
};
} // namespace nenenib::application
