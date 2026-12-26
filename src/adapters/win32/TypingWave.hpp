#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace nenenib::adapters::win32
{
// タイプライターの音の素材の形（ADR 0211）。PCM 16 bit・48 kHz・モノラルの 1 つだけ。
inline constexpr std::uint32_t typing_wave_rate = 48'000;
inline constexpr std::uint16_t typing_wave_channels = 1;
inline constexpr std::uint16_t typing_wave_bits = 16;

// WAV ファイルのバイト列から PCM の範囲を返す純関数（写さない）。短い・形式が違う・書いてある
// 大きさがバイト列に収まらない・音が 1 つも無いものは値なし。
[[nodiscard]] std::optional<std::span<const std::byte>>
typing_wave_pcm(std::span<const std::byte> file) noexcept;
} // namespace nenenib::adapters::win32
