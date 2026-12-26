#pragma once

#include <cstdint>

namespace nenenib::core
{
// このビルドにタイプライターの音が入っているか（ADR 0211 の決定 6 の追補）。入っていなければ設定の
// 行と `:set` の候補に音の名前を出さない。
enum class TypingSoundMaterial : std::uint8_t
{
    absent,
    included
};
} // namespace nenenib::core
