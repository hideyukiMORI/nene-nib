#pragma once

#include "ExRange.hpp"
#include "Offset.hpp"
#include "VimSearchNotice.hpp"
#include "VimSearchSnapshot.hpp"

#include <optional>
#include <string>
#include <vector>

namespace nenenib::core
{
// 検索と `;` を含む範囲を歩いて解いた答え（ADR 0168 の追補・#2084 #2343）。行と一緒に、歩いたことで
// 変わる物を値で返す（書くのは呼ぶ側）。range は番地ごとに行番号 1 つにした範囲で、行の外と逆向きは
// まだ断っていない。failure があれば歩くのをそこで止めた（E486 E385 E384 E35 E33 E20）。
struct VimExLocation
{
    ExRange range;
    std::optional<VimSearchNotice> failure;
    // 直前の検索の新しい値（パターン・向き・足し）。空は変わらない（`\/` `\?`）。
    std::optional<VimSearchSnapshot> search;
    // `;` が動かしたカーソル（`;` ごとにその行の中へ桁を寄せた位置）。空は動いていない。
    std::optional<Offset> cursor;
    // 打ったパターン（検索の履歴に足す・Vim の SEARCH_HIS）。
    std::vector<std::string> searched;
    // 最後の検索が本文の端で折り返した報せ。
    std::optional<VimSearchNotice> wrapped;
};
} // namespace nenenib::core
