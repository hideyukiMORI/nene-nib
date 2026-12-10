#pragma once

#include <cstdint>

namespace nenenib::core
{
// 掴んだ文字を落とすときの種類（#2186 の段 1）。離した瞬間に Ctrl を押していれば複写、押して
// いなければ移動。
enum class TextDropKind : std::uint8_t
{
    move,
    copy
};
} // namespace nenenib::core
