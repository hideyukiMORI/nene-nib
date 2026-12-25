#pragma once

#include <windows.h>
#include <xaudio2.h>

namespace nenenib::adapters::win32
{
// XAudio2 の voice の放し方。IUnknown ではなく、DestroyVoice で放す（ComPtr を使えない）。
struct AudioVoiceRelease
{
    void operator()(IXAudio2Voice *voice) const noexcept
    {
        voice->DestroyVoice();
    }
};
} // namespace nenenib::adapters::win32
