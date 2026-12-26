#include "TypingSoundDeck.hpp"

#include "TypingSoundAnswers.hpp"
#include "TypingSoundCue.hpp"
#include "TypingWave.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
[[nodiscard]] WAVEFORMATEX wave_format() noexcept
{
    constexpr WORD block = typing_wave_channels * typing_wave_bits / 8U;
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = typing_wave_channels;
    format.nSamplesPerSec = typing_wave_rate;
    format.nAvgBytesPerSec = typing_wave_rate * block;
    format.nBlockAlign = block;
    format.wBitsPerSample = typing_wave_bits;
    return format;
}
} // namespace

std::expected<TypingSoundDeck::Sounds, application::TypingSoundState>
TypingSoundDeck::sounds_of(const TypingSoundWaves &waves) noexcept
{
    const auto &keys = waves.keys;
    const Sounds files{keys.at(0), keys.at(1),  keys.at(2),
                       keys.at(3), waves.erase, waves.line_break};
    Sounds sounds{};
    for (std::size_t index = 0; index < files.size(); ++index)
    {
        const auto pcm = typing_wave_pcm(files.at(index));
        if (!pcm.has_value())
        {
            return std::unexpected(application::TypingSoundState::failed);
        }
        sounds.at(index) = pcm.value();
    }
    return sounds;
}

TypingSoundDeck::Opened TypingSoundDeck::open(const TypingSoundWaves &waves)
{
    const auto sounds = sounds_of(waves);
    if (!sounds.has_value())
    {
        return std::unexpected(sounds.error());
    }
    std::unique_ptr<TypingSoundDeck> deck(new TypingSoundDeck(sounds.value()));
    const HRESULT started = deck->start();
    if (FAILED(started))
    {
        return std::unexpected(typing_open_failure(started));
    }
    return deck;
}

HRESULT TypingSoundDeck::start() noexcept
{
    if (FAILED(mta_.result()))
    {
        return mta_.result();
    }
    // SDK のデスクトップ向けの入口は、最初の呼び出しで xaudio2_9.dll を System32 から読み込む
    // （import も遅延読み込みも足さない・ADR 0130）。
    const HRESULT created = XAudio2Create(engine_.GetAddressOf(), 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(created))
    {
        return created;
    }
    IXAudio2MasteringVoice *master = nullptr;
    const HRESULT mastered = engine_->CreateMasteringVoice(&master);
    if (FAILED(mastered))
    {
        return mastered;
    }
    master_.reset(master);
    return add_voices();
}

HRESULT TypingSoundDeck::add_voices() noexcept
{
    const WAVEFORMATEX format = wave_format();
    for (auto &slot : voices_)
    {
        IXAudio2SourceVoice *voice = nullptr;
        const HRESULT added = engine_->CreateSourceVoice(&voice, &format, XAUDIO2_VOICE_NOPITCH);
        if (FAILED(added))
        {
            return added;
        }
        slot.reset(voice);
    }
    return S_OK;
}

TypingSoundDeck::Pcm TypingSoundDeck::pcm_of(core::TypingSound sound) const noexcept
{
    switch (sound.cue)
    {
    case core::TypingSoundCue::key:
        return sounds_.at(std::min<std::size_t>(sound.variant, key_sounds - 1));
    case core::TypingSoundCue::erase:
        return sounds_.at(key_sounds);
    case core::TypingSoundCue::line_break:
        return sounds_.at(key_sounds + 1);
    }
    std::unreachable();
}

application::TypingSoundState TypingSoundDeck::play(core::TypingSound sound) noexcept
{
    const Pcm pcm = pcm_of(sound);
    XAUDIO2_BUFFER buffer{};
    buffer.Flags = XAUDIO2_END_OF_STREAM;
    buffer.AudioBytes = static_cast<UINT32>(pcm.size());
    buffer.pAudioData = std::bit_cast<const BYTE *>(pcm.data());
    IXAudio2SourceVoice &voice = *voices_.at(turn_.next(sound.cue));
    HRESULT result = voice.Stop(0);
    result = SUCCEEDED(result) ? voice.FlushSourceBuffers() : result;
    result = SUCCEEDED(result) ? voice.SubmitSourceBuffer(&buffer) : result;
    result = SUCCEEDED(result) ? voice.Start(0) : result;
    return typing_play_answer(result);
}

void TypingSoundDeck::pause() noexcept
{
    engine_->StopEngine();
}

bool TypingSoundDeck::resume() noexcept
{
    return SUCCEEDED(engine_->StartEngine());
}
} // namespace nenenib::adapters::win32
