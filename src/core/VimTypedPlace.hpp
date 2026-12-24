#pragma once

#include "Offset.hpp"
#include "VimSearchNotice.hpp"

#include <optional>

namespace nenenib::core
{
// 検索の行が着いた所（#2469）。at は足しを当てた位置、hit は最後の当たりの端（`e`
// は最後の文字・ほかは 始まり）で、足しを当てる前の位置。inclusive はどれかの検索に `e`
// があったか（オペレータが着いた文字を 含む・Vim の oap->inclusive は 1 度立つと戻らない）。wrapped
// は最後に折り返した検索の報せ。
struct VimTypedPlace
{
    Offset at;
    Offset hit;
    bool inclusive;
    std::optional<VimSearchNotice> wrapped;
};
} // namespace nenenib::core
