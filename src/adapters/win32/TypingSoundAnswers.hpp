#pragma once

#include "TypingSoundState.hpp"

#include <windows.h>

namespace nenenib::adapters::win32
{
// XAudio2 の答えを port の答えへ写す純関数（ADR 0211 の決定 3・ARC-010・段 S0 の実測）。

// 開けなかった理由。使える音の機器が 1 つも無ければ CreateMasteringVoice が ERROR_NOT_FOUND
// を返す。
[[nodiscard]] constexpr application::TypingSoundState typing_open_failure(HRESULT result) noexcept
{
    return result == HRESULT_FROM_WIN32(ERROR_NOT_FOUND) ? application::TypingSoundState::no_device
                                                         : application::TypingSoundState::failed;
}

// 鳴らす呼び出しの答え。XAUDIO2_E_INVALID_CALL は voice の待ち行列（64）が一杯のときにも返るので、
// その音だけ捨てて ready のまま続ける。ほかの失敗は engine を捨てる。
[[nodiscard]] constexpr application::TypingSoundState typing_play_answer(HRESULT result) noexcept
{
    constexpr auto invalid_call = static_cast<HRESULT>(0x88960001U);
    return SUCCEEDED(result) || result == invalid_call ? application::TypingSoundState::ready
                                                       : application::TypingSoundState::failed;
}
} // namespace nenenib::adapters::win32
