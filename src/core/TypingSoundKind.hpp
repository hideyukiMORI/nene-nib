#pragma once

#include <cstdint>

namespace nenenib::core
{
// タイプライターの音の種類（ADR 0211 の決定 6・D170「何種類かから」）。携帯型・重い事務用・電動。
// 値を足すと種類の表 typing_sound_kinds の大きさがコンパイルで落ち、音のファイルが無ければ
// CNF-018 が落ちる。
enum class TypingSoundKind : std::uint8_t
{
    portable,
    office,
    electric
};
} // namespace nenenib::core
