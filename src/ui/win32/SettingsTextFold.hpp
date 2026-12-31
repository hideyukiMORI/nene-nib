#pragma once

#include <cstdint>

namespace nenenib::ui::win32
{
// 設定の面の文字組みが箱に入り切らないときの形（#2523）。
// - plain: 折らない・切らない（幅を測る広い箱）。
// - trimmed: 折らない。末尾を「…」で切る。
// - folded: 箱の幅で折り返す。箱の高さに入り切らない末尾を「…」で切る。
// - words: 箱の幅で折り返す（語が箱より長ければ語の中で）。切らない。
// - characters: どの字の間でも折り返す。切らない。
// 切る形（trimmed・folded）の DirectWrite は、箱より長い 1 語（空白の無いパス）を折らずにその行で
// 切るので、パスの末尾を残す欄は切らない形で組む（#2532）。
enum class SettingsTextFold : std::uint8_t
{
    plain,
    trimmed,
    folded,
    words,
    characters,
};
} // namespace nenenib::ui::win32
