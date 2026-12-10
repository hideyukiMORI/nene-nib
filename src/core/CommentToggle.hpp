#pragma once

#include "CommentEdit.hpp"
#include "CommentTokens.hpp"
#include "LineNumber.hpp"
#include "TextBuffer.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace nenenib::core
{
// 行コメントを付けるか外すか（#2150・#1000・ADR 0165 の追補 A2）。通常モードの Ctrl+/ と Vim の
// `gc` が同じこの 1 本を読む。lines
// は対象の行の内容（改行を含まない）で、答えは行ごとの編集の列（行の
// 順・行の中は左から）。空の行（空か、空白と Tab だけ）は付けない・外さない・数えない。空でない行が
// 全部コメントなら記号と直後の空白 1 つを外し、そうでなければ空でない全部の行に「記号 + 空白」を、
// 行頭の空白のバイト数がいちばん少ない行のその位置に入れる。付けてから外すと元に戻る。
[[nodiscard]] std::vector<CommentEdit> comment_toggled(std::span<const std::string> lines,
                                                       const CommentTokens &tokens);

// 本文の first から last までの行（両端を含む）に comment_toggled
// を当てた編集を、本文の位置の編集の列
// にする（行の順・行の中は左から・本文は改行を含まない）。通常モードの Ctrl+/ と Vim の `gc` が同じ
// この 1 本を読み、controller は矩形の編集と同じく 1 つの置き換えに畳む（ADR 0165 の追補 A3）。行の
// 間のバイトに触れないので、改行の形（CRLF・LF の文書の lone CR）はそのまま残る。
[[nodiscard]] std::vector<VimBlockEdit> comment_line_edits(const TextBuffer &text, LineNumber first,
                                                           LineNumber last,
                                                           const CommentTokens &tokens);

// comment_line_edits の答えを当てた後の本文が limit バイトに収まるか（ADR 0165 の追補 A7）。Vim の
// `gc`（収まらなければ too_large）と通常モードの Ctrl+/（収まらなければ 1 行知らせる）が同じこの
// 1 本を読む。記号の文字列に改行は無いので、文書の改行の形で増え方は変わらない。
[[nodiscard]] bool comment_edits_fit(const TextBuffer &text, std::span<const VimBlockEdit> edits,
                                     std::size_t limit) noexcept;
} // namespace nenenib::core
