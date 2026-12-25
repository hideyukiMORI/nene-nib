#pragma once

#include <cstdint>

namespace nenenib::core
{
// タイプライターの音の種類（ADR 0210 の決定 6・D170「何種類かから」）。携帯型・重い事務用・電動。
// 値を足すと名前の表 typing_sound_kind_names の大きさがコンパイルで落ちる。種類の数と名前は仮で、
// 製品に音が入る（段 S4）前に施主が決める。
enum class TypingSoundKind : std::uint8_t
{
    portable,
    office,
    electric
};
} // namespace nenenib::core
