#pragma once

#include "Offset.hpp"
#include "TextBuffer.hpp"
#include "VimMatchRequest.hpp"
#include "VimPattern.hpp"
#include "VimSearchNoticeKind.hpp"
#include "VimSearchOffset.hpp"

#include <expected>
#include <optional>

namespace nenenib::core
{
// 検索が足しごと着いた位置 at（行の内容の終わりに着くこともある）と、足しを当てる前の当たりの端
// hit、 本文の端で折り返したか。
struct VimSearchLanding
{
    Offset at;
    Offset hit;
    bool wrapped;
};

// 足しを使う検索の問い（Vim の do_search が searchit を呼ぶ前・#2469）。`e` は当たりの終わりへ着く
// 問いにし、文字の足しは起点を足しの分だけ逆へ動かす（`?foo?e+2` の `n`
// が同じ当たりに留まらない）。 本文の端を越えたら本文の外の起点にする。行の足しと足し無しは request
// のまま。
[[nodiscard]] VimMatchRequest vim_offset_request(const TextBuffer &text, VimMatchRequest request,
                                                 const std::optional<VimSearchOffset> &offset);

// 当たりの端 hit（`e`
// は最後の文字・ほかは始まり）に足しを足した位置。行の足しは本文の中へ寄せた行の
// 頭、文字の足しは改行を 1 文字に数えずに歩き、本文の端で止まる。
[[nodiscard]] Offset vim_offset_landed(const TextBuffer &text, Offset hit,
                                       const std::optional<VimSearchOffset> &offset);

// 上の 2 つで vim_find_match の 1 本を挟んだ検索（検索の鍵の 1 回分）。
[[nodiscard]] std::expected<VimSearchLanding, VimSearchNoticeKind>
vim_find_landing(const TextBuffer &text, const VimPattern &pattern, const VimMatchRequest &request,
                 const std::optional<VimSearchOffset> &offset);
} // namespace nenenib::core
