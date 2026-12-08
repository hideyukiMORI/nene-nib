#pragma once

#include "Offset.hpp"
#include "OffsetRange.hpp"

#include <string>
#include <string_view>

namespace nenenib::core
{
// 読み直しの 1 区間の置き換え（ADR 0202 の決定 5）。range は今の本文の上の区間（共通の頭と共通の
// 尻を除いた所）、text はその区間に入る読み直した本文の字、caret は置き換えた後の本文の上の
// キャレット（区間より前はそのまま・後ろは長さの差だけずらす・中は同じバイト位置を新しい区間の中へ
// 寄せてコードポイントの頭へ）。区間の端はコードポイントの境目で、CRLF を割らない。2 つの本文が
// 同じなら区間も字も空。公開 aggregate（CPP-003）。
struct ReloadSpan
{
    OffsetRange range;
    std::string text;
    Offset caret;
};

// before（今の本文）と after（読み直した本文）の 1 区間の差分と、置き換えた後のキャレット。どちらも
// 正しい UTF-8 であること（本文の不変条件）。全文を 1 回ずつ歩く純関数。
[[nodiscard]] ReloadSpan reload_span(std::string_view before, std::string_view after, Offset caret);
} // namespace nenenib::core
