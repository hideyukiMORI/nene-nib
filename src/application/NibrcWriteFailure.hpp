#pragma once

#include <cstdint>

namespace nenenib::application
{
// `.nibrc` の行の書き直しを置けなかった理由（ADR 0206 の決定 8・9・#2200 の段 4）。changed は
// 読んだ後に中身が変わった（読み直して当て直す）、unwritable は書けない（読み取り専用・拒否・共有
// 違反・ほかの Nib が書いている最中）。
enum class NibrcWriteFailure : std::uint8_t
{
    changed,
    unwritable
};
} // namespace nenenib::application
