#pragma once

#include "AudioVoiceRelease.hpp"
#include "MtaUsage.hpp"
#include "TypingSound.hpp"
#include "TypingSoundState.hpp"
#include "TypingSoundWaves.hpp"
#include "TypingVoiceTurn.hpp"

#include <array>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <windows.h>
#include <wrl/client.h>
#include <xaudio2.h>

namespace nenenib::adapters::win32
{
// 音を鳴らせる状態の engine の箱（ADR 0211 の決定 2・5）。XAudio2 の engine 1 個・mastering voice 1
// 本・source voice 4 本と、鳴らす PCM の範囲を持つ。callback は登録しない（OS の部品のスレッドに
// Nib のコードを乗せない・CNF-017）。箱は 1 度に 1 つのスレッドだけが触る（Win32TypingSound が
// unique_ptr で 受け渡す）。open・pause・resume は worker、play は UI スレッドが呼ぶ。破棄は worker
// で、オンのまま窓を閉じるときだけ UI スレッド（Win32TypingSound のデストラクタの注）。
class TypingSoundDeck final
{
  public:
    using Opened = std::expected<std::unique_ptr<TypingSoundDeck>, application::TypingSoundState>;

    // 素材を読んで engine と voice を作る。機器が無ければ no_device、ほかの失敗と素材の形の違いは
    // failed。
    [[nodiscard]] static Opened open(const TypingSoundWaves &waves);
    ~TypingSoundDeck() = default;
    TypingSoundDeck(const TypingSoundDeck &) = delete;
    TypingSoundDeck(TypingSoundDeck &&) = delete;
    TypingSoundDeck &operator=(const TypingSoundDeck &) = delete;
    TypingSoundDeck &operator=(TypingSoundDeck &&) = delete;

    // 1 音を鳴らす（Stop → FlushSourceBuffers → SubmitSourceBuffer → Start）。待ち行列が一杯なら
    // その音だけ捨てて ready、ほかの失敗は failed。
    [[nodiscard]] application::TypingSoundState play(core::TypingSound sound) noexcept;
    // 処理スレッドを止める / 作り直す。
    void pause() noexcept;
    [[nodiscard]] bool resume() noexcept;

  private:
    using Pcm = std::span<const std::byte>;
    static constexpr std::size_t key_sounds = 4;
    // 打鍵 4 つ・消し・改行の順。
    using Sounds = std::array<Pcm, key_sounds + 2>;

    explicit TypingSoundDeck(const Sounds &sounds) noexcept : sounds_(sounds) {}
    [[nodiscard]] static std::expected<Sounds, application::TypingSoundState>
    sounds_of(const TypingSoundWaves &waves) noexcept;
    [[nodiscard]] HRESULT start() noexcept;
    [[nodiscard]] HRESULT add_voices() noexcept;
    [[nodiscard]] Pcm pcm_of(core::TypingSound sound) const noexcept;

    Sounds sounds_;
    TypingVoiceTurn turn_;
    // 放す順は宣言の逆（source voice → mastering voice → engine → MTA）。
    MtaUsage mta_;
    Microsoft::WRL::ComPtr<IXAudio2> engine_;
    std::unique_ptr<IXAudio2MasteringVoice, AudioVoiceRelease> master_;
    std::array<std::unique_ptr<IXAudio2SourceVoice, AudioVoiceRelease>, typing_voice_count> voices_;
};
} // namespace nenenib::adapters::win32
