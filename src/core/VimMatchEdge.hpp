#pragma once

#include <cstdint>

namespace nenenib::core
{
// 当たりのどちらの端へ着くか（Vim の searchit の SEARCH_END・#2469）。end は当たりの最後の文字で、
// 起点の行の当たりも終わりで比べる（`/foo/e` は起点を含む当たりの終わりへも着く）。空の当たりは
// どちらも始まり。
enum class VimMatchEdge : std::uint8_t
{
    begin,
    end
};
} // namespace nenenib::core
