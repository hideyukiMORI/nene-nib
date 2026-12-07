#pragma once

#include <cstdint>

namespace nenenib::application
{
// 保存の前の確かめが立てる問い（ADR 0202 の決定 6）。changed は開いた後（か保存した後）に外で
// 中身が書き換わった、missing はファイルが無い（外で消された・名前が変わった）。どちらも保存は
// 書かずに止まり、ui が ask_save で聞いて答えの一歩を送る。
enum class OutsideQuestion : std::uint8_t
{
    changed,
    missing
};
} // namespace nenenib::application
