#pragma once

#include <cstdint>

namespace nenenib::application
{
// 面に焦点があるときの鍵（ADR 0162 の決定 4）。ui が打った鍵をこの値へ写し、Vim の鍵の表は
// 通らない。j と down、k と up、l と right、h と left はそれぞれ同じ動き（鍵の写しを表のまま
// 書けるよう値は分ける）。値が増えたら写し先の switch がコンパイルで落ちる（CPP-002）。
// #2119 の段 1（ADR 0162 の 2026-12-07 の追補）: g（2 打で先頭）・capital_g と end（末尾）・home
// （先頭）・page_up / page_down（1 画面）・slash / question（名前を探す入力行）・n / capital_n
// （次・前の当たり）。大文字の値は Shift を押した文字（ui は WM_CHAR の文字で写す）。
// #2226 の段 1: capital_r（R・開いていて読み込み済みのフォルダを読み直す）。
enum class ExplorerKeyKind : std::uint8_t
{
    j,
    k,
    h,
    l,
    enter,
    esc,
    down,
    up,
    left,
    right,
    g,
    capital_g,
    home,
    end,
    page_up,
    page_down,
    slash,
    question,
    n,
    capital_n,
    capital_r
};
} // namespace nenenib::application
