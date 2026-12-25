#pragma once

#include <cstdint>

namespace nenenib::core
{
// タイプライターの音の合図の種類（ADR 0211 の決定 4・D170 の (6)）。打鍵・消し（軽い別の音）・改行
// （紙送り＋ベル）。
enum class TypingSoundCue : std::uint8_t
{
    key,
    erase,
    line_break
};
} // namespace nenenib::core
