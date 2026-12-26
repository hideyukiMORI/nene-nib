#pragma once

#include <array>
#include <cstddef>
#include <span>

namespace nenenib::adapters::win32
{
// 1 種類ぶんのタイプライターの音の素材（ADR 0211 の決定 7）。打鍵 4 つ・消し・改行の、WAV ファイル
// 1 つずつのバイト列。鳴らす音は写さずこのバイト列を指すので、process の終わりまで動かない場所に
// 置く。
struct TypingSoundWaves
{
    std::array<std::span<const std::byte>, 4> keys{};
    std::span<const std::byte> erase;
    std::span<const std::byte> line_break;
};
} // namespace nenenib::adapters::win32
