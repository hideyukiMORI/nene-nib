#pragma once

#include <cstdint>

namespace nenenib::application
{
// `.nibrc` を読めなかった理由（ADR 0206 の決定 2・#2373）。どれも起動を止めず、1 行の知らせに
// なる。無いことは失敗ではない（read が値なしを返す）。too_large は上限 core::nibrc_byte_limit を
// 超えた（全体を読まない）、unreadable は在るのに読めない（拒否・共有違反・フォルダ・途中の失敗）。
enum class NibrcFailure : std::uint8_t
{
    too_large,
    unreadable
};
} // namespace nenenib::application
