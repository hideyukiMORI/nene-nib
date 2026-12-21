#pragma once

#include "Language.hpp"
#include "LexState.hpp"

#include <optional>
#include <string_view>

namespace nenenib::core
{
// 閉じタグを入れるかを問う材料（#2128 の段 2・ADR 0209 の決定 1）。before は窓の頭（行の頭か文書の
// 頭）からキャレットまでで、最後の字が打った字（`>` か `/`）。窓の大きさは closing_tag_open_limit
// と closing_tag_scan_limit（頭の揃え方は closing_tag_window_head）。begin は窓の頭の字句の状態で、
// 値なしは場所を見分けられない（巨大な行・字句器を通さない行）。after はキャレットから行の終わり
// まで（改行を含まない・最大 closing_tag_after_limit バイト）。
struct ClosingTagRequest
{
    std::string_view before;
    std::optional<LexState> begin;
    std::string_view after;
    Language language = Language::html;
};
} // namespace nenenib::core
