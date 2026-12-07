#pragma once

#include <cstdint>

namespace nenenib::application
{
// 保存の前の確かめが見た外の様子（ADR 0202 の決定 6）。changed は開いた後（か保存した後）に外で
// 中身が書き換わった、missing はファイルが無い（外で消された・名前が変わった）。
enum class OutsideChange : std::uint8_t
{
    changed,
    missing
};
} // namespace nenenib::application
