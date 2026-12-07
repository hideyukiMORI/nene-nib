#pragma once

#include <cstdint>

namespace nenenib::application
{
// 保存の前に外の変更を確かめるか（ADR 0202 の決定 6）。overwrite を立てるのは問いの答え
// 「上書きして保存」「元の場所に作り直す」と引数なしの `:w!` だけで、Ctrl+S とふつうの `:w` は
// 必ず確かめる。
enum class SaveGuard : std::uint8_t
{
    check,
    overwrite
};
} // namespace nenenib::application
