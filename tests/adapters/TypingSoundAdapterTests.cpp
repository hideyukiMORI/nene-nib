// #2505・#2515（ADR 0211）: タイプライターの音の adapter。WAV の読み・voice
// の割り当て・答えの写しは 純関数で試し、XAudio2 の実物には全部 0
// の波形だけを流す（耳に聞こえない。流す前に全部 0 を 確かめる）。音の機器の無い機械では no_device
// を合格にする。時計を読まず、worker の合図だけを待つ。
#include "EmbeddedTypingSounds.hpp"
#include "TypingSound.hpp"
#include "TypingSoundAnswers.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSoundSource.hpp"
#include "TypingSoundState.hpp"
#include "TypingSoundWaves.hpp"
#include "TypingSounds.hpp"
#include "TypingVoiceTurn.hpp"
#include "TypingWave.hpp"
#include "Win32TypingSound.hpp"
#include "Win32Worker.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <semaphore>
#include <span>
#include <stop_token>
#include <string_view>
#include <vector>
#include <windows.h>

#include <combaseapi.h>

namespace
{
namespace win32 = nenenib::adapters::win32;
using nenenib::application::TypingSoundState;
using nenenib::core::TypingSoundCue;
using nenenib::core::TypingSoundKind;
using nenenib::core::TypingSoundMaterial;
using Wave = std::vector<std::byte>;

std::size_t &failures()
{
    static std::size_t count = 0;
    return count;
}

std::size_t &checks()
{
    static std::size_t count = 0;
    return count;
}

void expect(bool held, std::string_view what)
{
    ++checks();
    if (!held)
    {
        ++failures();
        std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
    }
}

void put_name(Wave &wave, std::string_view name)
{
    std::ranges::transform(name, std::back_inserter(wave),
                           [](char letter) { return static_cast<std::byte>(letter); });
}

void put_number(Wave &wave, std::uint32_t value, std::size_t size)
{
    for (std::size_t index = 0; index < size; ++index)
    {
        wave.push_back(static_cast<std::byte>((value >> (index * 8U)) & 0xFFU));
    }
}

// 全部 0 の PCM 16 bit・モノラルの WAV。
[[nodiscard]] Wave silent_wave(std::uint32_t pcm_bytes, std::uint32_t rate = 48'000)
{
    Wave wave;
    put_name(wave, "RIFF");
    put_number(wave, 36 + pcm_bytes, 4);
    put_name(wave, "WAVEfmt ");
    put_number(wave, 16, 4);
    put_number(wave, 1, 2);
    put_number(wave, 1, 2);
    put_number(wave, rate, 4);
    put_number(wave, rate * 2, 4);
    put_number(wave, 2, 2);
    put_number(wave, 16, 2);
    put_name(wave, "data");
    put_number(wave, pcm_bytes, 4);
    wave.resize(wave.size() + pcm_bytes, std::byte{0});
    return wave;
}

// ---------------------------------------------------------------- 純関数

constexpr std::size_t header_size = 44;

[[nodiscard]] bool refused(const Wave &wave)
{
    return !win32::typing_wave_pcm(wave).has_value();
}

[[nodiscard]] Wave with_byte(Wave wave, std::size_t at, std::uint8_t value)
{
    wave.at(at) = std::byte{value};
    return wave;
}

void verify_wave_reading()
{
    const Wave whole = silent_wave(96);
    const auto pcm = win32::typing_wave_pcm(whole);
    expect(pcm.has_value() && pcm.value().size() == 96 &&
               pcm.value().data() == whole.data() + header_size,
           "a PCM 16-bit 48 kHz mono wave yields its samples without a copy");
    Wave listed = silent_wave(4);
    Wave odd;
    put_name(odd, "LIST");
    put_number(odd, 3, 4);
    odd.resize(odd.size() + 4, std::byte{0});
    listed.insert(listed.begin() + 12, odd.begin(), odd.end());
    listed.at(4) = static_cast<std::byte>(listed.size() - 8);
    expect(win32::typing_wave_pcm(listed).has_value(),
           "an unknown odd-sized chunk before the format is stepped over");
}

void verify_wave_refusals()
{
    const Wave whole = silent_wave(8);
    bool every_cut = true;
    for (std::size_t size = 0; size < whole.size(); ++size)
    {
        every_cut = every_cut && !win32::typing_wave_pcm(std::span(whole).first(size)).has_value();
    }
    expect(every_cut, "a wave cut at any byte is refused");
    expect(refused(silent_wave(0)), "a wave without samples is refused");
    expect(refused(silent_wave(8, 44'100)), "another sample rate is refused");
    expect(refused(with_byte(whole, 20, 3)), "a float format is refused");
    expect(refused(with_byte(whole, 22, 2)), "stereo is refused");
    expect(refused(with_byte(whole, 34, 8)), "8-bit samples are refused");
    expect(refused(with_byte(whole, 0, 'X')) && refused(with_byte(whole, 8, 'X')),
           "a file that is not RIFF WAVE is refused");
    expect(refused(with_byte(whole, 40, 9)), "samples longer than the file are refused");
    expect(refused(with_byte(whole, 43, 0xFF)), "a huge sample size is refused");
    expect(refused(with_byte(whole, 4, 0xFF)), "a RIFF size longer than the file is refused");
    expect(refused(with_byte(whole, 40, 7)), "half a sample is refused");
    Wave unformatted = whole;
    unformatted.erase(unformatted.begin() + 12, unformatted.begin() + 36);
    unformatted.at(4) = static_cast<std::byte>(unformatted.size() - 8);
    expect(refused(unformatted), "samples before a format are refused");
}

void verify_voice_turns()
{
    win32::TypingVoiceTurn turn;
    std::vector<std::size_t> voices;
    for (const auto cue : {TypingSoundCue::key, TypingSoundCue::erase, TypingSoundCue::line_break,
                           TypingSoundCue::key, TypingSoundCue::key, TypingSoundCue::line_break,
                           TypingSoundCue::erase})
    {
        voices.push_back(turn.next(cue));
    }
    expect(voices == std::vector<std::size_t>{0, 1, 3, 2, 0, 3, 1},
           "keys and erases take three voices oldest first, the line break keeps its own");
}

void verify_answers()
{
    expect(win32::typing_open_failure(HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) ==
                   TypingSoundState::no_device &&
               win32::typing_open_failure(E_FAIL) == TypingSoundState::failed,
           "only a missing device opens as no_device");
    expect(win32::typing_play_answer(S_OK) == TypingSoundState::ready &&
               win32::typing_play_answer(static_cast<HRESULT>(0x88960001U)) ==
                   TypingSoundState::ready &&
               win32::typing_play_answer(E_FAIL) == TypingSoundState::failed,
           "a full queue drops one sound, another failure drops the engine");
}

// ---------------------------------------------------------------- exe に埋めた音（鳴らさない）

[[nodiscard]] int sample_at(std::span<const std::byte> pcm, std::size_t index)
{
    const auto low = std::to_integer<std::uint16_t>(pcm[index * 2]);
    const auto high = std::to_integer<std::uint16_t>(pcm[index * 2 + 1]);
    return static_cast<std::int16_t>(static_cast<std::uint16_t>(low | (high << 8U)));
}

// 採用案 §4.2 の条件（長さの上限・頂点・頭の無音 2 ms 以下・無音で終わる）に合うか。
[[nodiscard]] bool fits(std::span<const std::byte> file, std::size_t longest_ms, double peak_db)
{
    const auto pcm = win32::typing_wave_pcm(file);
    if (!pcm.has_value())
    {
        return false;
    }
    constexpr std::size_t samples_per_ms = win32::typing_wave_rate / 1000;
    const std::size_t count = pcm.value().size() / sizeof(std::int16_t);
    int peak = 0;
    for (std::size_t index = 0; index < count; ++index)
    {
        peak = (std::max)(peak, std::abs(sample_at(pcm.value(), index)));
    }
    std::size_t onset = 0;
    while (onset < count && std::abs(sample_at(pcm.value(), onset)) * 100 < peak)
    {
        ++onset;
    }
    return count <= longest_ms * samples_per_ms && onset <= 2 * samples_per_ms &&
           std::abs(20.0 * std::log10(peak / 32768.0) - peak_db) <= 0.2 &&
           sample_at(pcm.value(), count - 1) == 0;
}

void verify_embedded_sounds()
{
    std::vector<std::span<const std::byte>> seen;
    for (const auto &[kind, feature] : nenenib::core::typing_sound_kinds)
    {
        const auto waves = win32::embedded_typing_sounds(kind);
        expect(waves.has_value(), "every kind of sound is embedded");
        if (!waves.has_value())
        {
            continue;
        }
        for (const auto key : waves.value().keys)
        {
            expect(fits(key, 150, -14.0), "an embedded key sound meets the conditions");
            seen.push_back(key);
        }
        expect(fits(waves.value().erase, 120, -14.0), "an embedded erase sound meets them");
        expect(fits(waves.value().line_break, 1500, -8.0), "an embedded line break meets them");
        seen.push_back(waves.value().erase);
        seen.push_back(waves.value().line_break);
    }
    bool distinct = true;
    for (std::size_t index = 0; index < seen.size(); ++index)
    {
        distinct = distinct &&
                   std::ranges::none_of(std::span(seen).subspan(index + 1), [&](const auto &later)
                                        { return std::ranges::equal(later, seen[index]); });
    }
    expect(seen.size() == 18 && distinct, "the 18 embedded sounds are all different");
    expect(win32::TypingSoundSource(&win32::embedded_typing_sounds).material() ==
               TypingSoundMaterial::included,
           "the product's source says the sounds are included");
}

// ---------------------------------------------------------------- 実物（全部 0 の波形）

[[nodiscard]] const Wave &silence()
{
    // 打鍵の長さ（150 ms）。
    static const Wave wave = silent_wave(14'400);
    return wave;
}

std::optional<win32::TypingSoundWaves> silent_waves(TypingSoundKind /*kind*/)
{
    const std::span<const std::byte> wave = silence();
    return win32::TypingSoundWaves{{wave, wave, wave, wave}, wave, wave};
}

std::optional<win32::TypingSoundWaves> broken_waves(TypingSoundKind /*kind*/)
{
    return win32::TypingSoundWaves{};
}

std::optional<win32::TypingSoundWaves> unread_waves(TypingSoundKind /*kind*/)
{
    return std::nullopt;
}

// 合図を 1 つ待って結果を引く。
[[nodiscard]] std::optional<TypingSoundState> arrived(win32::Win32TypingSound &sound,
                                                      std::counting_semaphore<> &signal)
{
    signal.acquire();
    return sound.collect();
}

// 載っている仕事が全部済むまで待つ（ワーカーは載せた順に 1 つずつ走る）。
void settle(win32::Win32Worker &worker)
{
    std::binary_semaphore done(0);
    worker.post([&done](const std::stop_token &) { done.release(); });
    done.acquire();
}

void verify_absent_material()
{
    win32::Win32Worker worker;
    {
        win32::Win32TypingSound sound(worker, win32::TypingSoundSource::absent());
        expect(win32::TypingSoundSource::absent().material() == TypingSoundMaterial::absent,
               "a build without sounds says so");
        expect(sound.prepare(TypingSoundKind::portable) == TypingSoundState::no_material &&
                   sound.play({}) == TypingSoundState::no_material && !sound.collect().has_value(),
               "a build without sounds answers no_material");
        sound.rest();
        sound.release();
    }
    expect(!worker.started(), "a build without sounds never wakes the worker");
    expect(GetModuleHandleW(L"xaudio2_9.dll") == nullptr,
           "a build without sounds never loads the audio engine");
}

void verify_unreadable_material()
{
    for (const auto read : {&broken_waves, &unread_waves})
    {
        std::counting_semaphore<> signal(0);
        win32::Win32Worker worker;
        win32::Win32TypingSound sound(worker, win32::TypingSoundSource(read));
        sound.bind([&signal] { signal.release(); });
        expect(win32::TypingSoundSource(read).material() == TypingSoundMaterial::included &&
                   sound.prepare(TypingSoundKind::office) == TypingSoundState::preparing,
               "the preparation is asked of the worker");
        expect(arrived(sound, signal) == std::optional{TypingSoundState::failed} &&
                   sound.play({}) == TypingSoundState::failed,
               "sounds that cannot be read end as failed");
    }
    expect(GetModuleHandleW(L"xaudio2_9.dll") == nullptr,
           "unreadable sounds never reach the audio engine");
}

// 窓に結ぶ前に準備が済む（起動の問いの箱で止まっている間など）。結んだときに 1 回だけ知らせる。
void verify_late_bind()
{
    std::counting_semaphore<> signal(0);
    win32::Win32Worker worker;
    win32::Win32TypingSound sound(worker, win32::TypingSoundSource(&unread_waves));
    static_cast<void>(sound.prepare(TypingSoundKind::portable));
    settle(worker);
    sound.bind([&signal] { signal.release(); });
    expect(signal.try_acquire() && !signal.try_acquire(),
           "a result that arrived before the window is bound is told once");
    expect(sound.collect() == std::optional{TypingSoundState::failed},
           "the result that arrived early is collected");
    sound.bind([&signal] { signal.release(); });
    expect(!signal.try_acquire(), "binding with nothing waiting tells nothing");
}

[[nodiscard]] bool plays_every_sound(win32::Win32TypingSound &sound)
{
    bool ready = true;
    for (std::uint8_t variant = 0; variant < 4; ++variant)
    {
        ready = ready && sound.play({TypingSoundCue::key, variant}) == TypingSoundState::ready;
    }
    return ready && sound.play({TypingSoundCue::erase, 0}) == TypingSoundState::ready &&
           sound.play({TypingSoundCue::line_break, 0}) == TypingSoundState::ready;
}

void verify_rest_and_wake(win32::Win32TypingSound &sound, std::counting_semaphore<> &signal,
                          win32::Win32Worker &worker)
{
    sound.rest();
    settle(worker);
    expect(!sound.collect().has_value() && plays_every_sound(sound),
           "the first signal after a sound does not rest");
    sound.rest();
    sound.rest();
    expect(sound.play({}) == TypingSoundState::preparing,
           "a sound while the engine is being rested is dropped");
    expect(arrived(sound, signal) == std::optional{TypingSoundState::ready},
           "the rested engine comes back");
    expect(sound.play({}) == TypingSoundState::preparing,
           "the first sound after a rest is dropped and wakes the engine");
    expect(arrived(sound, signal) == std::optional{TypingSoundState::ready} &&
               plays_every_sound(sound),
           "the engine sounds again after the wake");
    sound.rest();
    sound.rest();
    expect(arrived(sound, signal) == std::optional{TypingSoundState::ready},
           "an unused engine rests again");
    sound.rest();
    settle(worker);
    expect(!sound.collect().has_value(), "a resting engine is not rested twice");
}

// 待ち行列（64）を越えて続けて鳴らしても engine を捨てない。
void verify_burst(win32::Win32TypingSound &sound)
{
    bool ready = true;
    for (std::size_t count = 0; count < 400; ++count)
    {
        ready = ready && sound.play({TypingSoundCue::line_break, 0}) == TypingSoundState::ready;
    }
    expect(ready, "a burst longer than the queue drops sounds, not the engine");
}

void verify_replacement(win32::Win32TypingSound &sound, std::counting_semaphore<> &signal,
                        win32::Win32Worker &worker)
{
    expect(sound.prepare(TypingSoundKind::office) == TypingSoundState::preparing &&
               sound.prepare(TypingSoundKind::electric) == TypingSoundState::preparing &&
               sound.play({}) == TypingSoundState::preparing,
           "a new kind is prepared behind the old one");
    settle(worker);
    // 1 つ目の準備は、2 つ目を頼む前に終わっていれば合図だけ残り、結果は捨てられている。
    signal.acquire();
    while (signal.try_acquire())
    {
    }
    expect(sound.collect() == std::optional{TypingSoundState::ready} &&
               !sound.collect().has_value() && plays_every_sound(sound),
           "only the last kind arrives");
    sound.release();
    settle(worker);
    expect(sound.play({}) == TypingSoundState::no_material && !sound.collect().has_value(),
           "a released sound is silent and leaves nothing behind");
}

void verify_silent_engine()
{
    const auto pcm = win32::typing_wave_pcm(silence());
    const bool silent = pcm.has_value() && std::ranges::all_of(pcm.value(), [](std::byte byte)
                                                               { return byte == std::byte{0}; });
    expect(silent, "every sample given to the real engine is zero");
    if (!silent)
    {
        return;
    }
    std::counting_semaphore<> signal(0);
    win32::Win32Worker worker;
    win32::Win32TypingSound sound(worker, win32::TypingSoundSource(&silent_waves));
    sound.bind([&signal] { signal.release(); });
    expect(sound.prepare(TypingSoundKind::portable) == TypingSoundState::preparing &&
               sound.play({}) == TypingSoundState::preparing,
           "sounds before the engine is ready are dropped");
    const auto opened = arrived(sound, signal);
    if (opened == std::optional{TypingSoundState::no_device})
    {
        expect(sound.play({}) == TypingSoundState::no_device, "without a device it stays silent");
        std::printf("not measured: this machine has no audio device\n");
        return;
    }
    expect(opened == std::optional{TypingSoundState::ready} && plays_every_sound(sound),
           "the engine opens on the worker and every sound is accepted");
    verify_rest_and_wake(sound, signal, worker);
    expect(sound.prepare(TypingSoundKind::portable) == TypingSoundState::preparing &&
               arrived(sound, signal) == std::optional{TypingSoundState::ready},
           "a resting engine is replaced by a running one");
    verify_burst(sound);
    verify_replacement(sound, signal, worker);
}

// engine の箱が残っているか。このスレッドは COM を始めないので、箱が保つ MTA が無くなれば
// 「初期化されていない」が返る。
[[nodiscard]] bool engine_kept() noexcept
{
    APTTYPE type{};
    APTTYPEQUALIFIER qualifier{};
    return CoGetApartmentType(&type, &qualifier) != CO_E_NOTINITIALIZED;
}

// 終わりの合図が来るまでワーカーを塞ぐ仕事を載せ、走り始めるまで待つ。
void hold_until_the_end(win32::Win32Worker &worker, std::binary_semaphore &gate)
{
    std::binary_semaphore holding(0);
    worker.post(
        [&holding, &gate](const std::stop_token &stop)
        {
            const std::stop_callback opened(stop, [&gate] { gate.release(); });
            holding.release();
            gate.acquire();
        });
    holding.acquire();
}

// 音を鳴らせる adapter を作り、ワーカーを塞いでから壊す。engine が無ければ偽。
[[nodiscard]] bool end_adapter(win32::Win32Worker &worker, std::binary_semaphore &gate,
                               std::counting_semaphore<> &signal, bool handed_to_worker)
{
    win32::Win32TypingSound sound(worker, win32::TypingSoundSource(&silent_waves));
    sound.bind([&signal] { signal.release(); });
    static_cast<void>(sound.prepare(TypingSoundKind::portable));
    if (arrived(sound, signal) != std::optional{TypingSoundState::ready})
    {
        return false;
    }
    expect(plays_every_sound(sound) && engine_kept(), "the engine is held while it sounds");
    hold_until_the_end(worker, gate);
    if (handed_to_worker)
    {
        // 2 回目で休む仕事が塞いだ仕事の後ろに載り、箱はその仕事が持つ。
        sound.rest();
        sound.rest();
    }
    return true;
}

// オンのまま窓を閉じる普通の終わり方。箱が手元にあれば adapter を壊すスレッドが、まだ走っていない
// 仕事にあればワーカーを壊すスレッドが放す（ADR 0211 の決定 3）。
void verify_end_with_engine(bool handed_to_worker)
{
    expect(!engine_kept(), "no engine is left before the end is checked");
    std::counting_semaphore<> signal(0);
    std::binary_semaphore gate(0);
    {
        win32::Win32Worker worker;
        if (!end_adapter(worker, gate, signal, handed_to_worker))
        {
            std::printf("not measured: this machine has no audio engine to end with\n");
            return;
        }
        expect(engine_kept() == handed_to_worker,
               "the adapter releases the engine it holds without the worker");
    }
    expect(!engine_kept(), "nothing of the engine is left after the worker ends");
    expect(!signal.try_acquire(), "a closed adapter tells nothing");
}

// 準備の途中に adapter が壊れる（窓を閉じた・ワーカーは後に壊れる）。
void verify_early_end()
{
    win32::Win32Worker worker;
    {
        win32::Win32TypingSound sound(worker, win32::TypingSoundSource(&silent_waves));
        static_cast<void>(sound.prepare(TypingSoundKind::portable));
    }
    settle(worker);
    expect(worker.started(), "an adapter destroyed while preparing leaves the worker running");
}
} // namespace

int main()
{
    verify_wave_reading();
    verify_wave_refusals();
    verify_voice_turns();
    verify_answers();
    verify_embedded_sounds();
    // DLL を読み込まないことを見る 3 つは、実物より前。
    verify_absent_material();
    verify_unreadable_material();
    verify_late_bind();
    verify_silent_engine();
    verify_early_end();
    verify_end_with_engine(false);
    verify_end_with_engine(true);
    std::printf("Typing sound: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
