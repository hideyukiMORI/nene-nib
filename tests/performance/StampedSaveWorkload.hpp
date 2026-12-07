#pragma once

#include <cstdint>

namespace nenenib::tests::performance
{
// 印のある文書の保存（#2166・ADR 0202 の決定 9）。controller-save-utf8-16mib と同じ本文を、開いた
// ときの印を持つ文書として保存し、保存の前の確かめ（stamp の 1 回）を含めた 1 回を測る。速さの
// ゲートの BENCHES には入れない（設計席が測る）。
enum class StampedSaveWorkload : std::uint8_t
{
    utf8
};
} // namespace nenenib::tests::performance
