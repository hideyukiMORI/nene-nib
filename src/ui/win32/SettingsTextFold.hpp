#pragma once

#include <cstdint>

namespace nenenib::ui::win32
{
// 設定の面の文字組みが箱に入り切らないときの形（#2523）。
// - plain: 折らない・切らない（幅を測る広い箱）。
// - trimmed: 折らない。末尾を「…」で切る。
// - folded: 箱の幅で折り返す。箱の高さに入り切らない末尾を「…」で切る。
enum class SettingsTextFold : std::uint8_t
{
    plain,
    trimmed,
    folded,
};
} // namespace nenenib::ui::win32
