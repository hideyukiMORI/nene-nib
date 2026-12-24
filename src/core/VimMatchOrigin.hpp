#pragma once

#include <cstdint>

namespace nenenib::core
{
// 検索の起点の置き方（#2469）。文字の足しは起点を足しの分だけ戻してから探すので、本文の外から
// 探し始めることがある（Vim の do_search の lnum 0 と最後の行 + 1）。
enum class VimMatchOrigin : std::uint8_t
{
    // from の位置から
    inside,
    // 本文の先頭の前から（前向きは 1 行目の頭の当たりも折り返さずに当たる）
    before_text,
    // 本文の末尾の後ろから
    after_text
};
} // namespace nenenib::core
