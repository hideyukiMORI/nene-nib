#pragma once

#include "LineNumber.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nenenib::core
{
// `%` の走査の途中（Issue #767・Vim の findmatchlimit の局所変数）。
// 行の全体は写さず、走査の位置の周りの塊（chunk・行の中の chunk_begin から）
// だけを本文から写して持つ（巨大な行で 1 打鍵が行を写さない・#2194 のレビュー m2）。
// index は行の中のバイト位置で、行の内容の終わり（Vim の NUL の桁）も取り得る。
// length は行の内容のバイト数。quotes は行の `"` が偶数個で引用符の内側を飛ばすか
// （do_quotes）で、走査が `"` に着いたときに初めて数える（数えるまで値なし）。
// inside は走査が越えた `"` の内側か（inquote）、depth は数えた入れ子（count）。
// start は行頭の本文のバイト位置で、matchparen の窓（ADR 0164 の決定 2）と
// 除く区間（決定 3）を本文の位置で比べる。reads は本文から塊を写した回数、
// widest は 1 回に写した最大のバイト数（試験が写しの大きさを縛る）。
// どの値も単独で妥当な公開 aggregate。
struct VimPairScan
{
    LineNumber line;
    std::size_t start;
    std::size_t length;
    std::string chunk;
    std::size_t chunk_begin;
    std::size_t index;
    std::optional<bool> quotes;
    bool inside;
    std::size_t depth;
    std::size_t reads;
    std::size_t widest;
};
} // namespace nenenib::core
