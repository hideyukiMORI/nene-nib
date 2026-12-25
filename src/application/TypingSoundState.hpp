#pragma once

#include <cstdint>

namespace nenenib::application
{
// タイプライターの音の port の答え（ADR 0211 の決定 1・ARC-010）。鳴らせる・準備の途中（その打鍵は
// 鳴らさず捨てる）・音の機器が無い・開けないか鳴らせない・このビルドに音が入っていない。どれでも
// 編集は止めない。
enum class TypingSoundState : std::uint8_t
{
    ready,
    preparing,
    no_device,
    failed,
    no_material
};
} // namespace nenenib::application
