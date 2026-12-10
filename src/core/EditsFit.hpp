#pragma once

#include "TextBuffer.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <span>

namespace nenenib::core
{
// 編集の列（本文の位置の順・重ならない）を当てた後の本文が limit バイトに収まるか。行コメント
// （Vim の `gc` と通常モードの Ctrl+/・ADR 0165 の追補 A7）と選んだ文字の落とし（#2186・複写で
// 増える）が同じこの 1 本を読む。上限は呼び出し元が渡す（製品は maximum_document_bytes）。
[[nodiscard]] bool edits_fit(const TextBuffer &text, std::span<const VimBlockEdit> edits,
                             std::size_t limit) noexcept;
} // namespace nenenib::core
