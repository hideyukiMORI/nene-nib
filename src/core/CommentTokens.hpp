#pragma once

#include "Language.hpp"

#include <optional>
#include <string_view>

namespace nenenib::core
{
// 言語の行コメントの記号（#2150・#1000・ADR 0165 の追補 A1・ADR 0165 の決定
// 2）。行コメントのある言語は line だけ、無い言語は block_open と block_close
// だけを持つ（行ごとに囲む）。どちらかは空でない。
struct CommentTokens
{
    std::string_view line;
    std::string_view block_open;
    std::string_view block_close;
};

// 言語 → 記号。表は CommentTokens.cpp の 1 つ（Language の宣言の順）で、通常モードの Ctrl+/ と Vim
// の `gc` が同じこの 1 本を引く。記号の無い言語（plain と JSON）は nullopt。
[[nodiscard]] std::optional<CommentTokens> comment_tokens(Language language) noexcept;
} // namespace nenenib::core
