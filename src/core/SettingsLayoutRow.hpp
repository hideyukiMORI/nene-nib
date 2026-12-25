#pragma once

#include "SettingsControl.hpp"
#include "SettingsSection.hpp"

#include <cstdint>

namespace nenenib::core
{
// 配置の入力の 1 行（#1836）。節（見出しを置く変わり目）と右端の部品。title と badge は `.nibrc`
// の札 を出す行だけの、名前の字と札の幅（物理画素・札が無ければ 0・D176 の (3)）。
struct SettingsLayoutRow
{
    SettingsSection section;
    SettingsControl control;
    std::int32_t title = 0;
    std::int32_t badge = 0;
};
} // namespace nenenib::core
