#pragma once

#include "LspPositionEncoding.hpp"
#include "LspTextEdit.hpp"
#include "Offset.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <optional>
#include <span>

namespace nenenib::core
{
// completion_edit_plan に渡す確定の編集（#2266）。main は確定の本体（今の本文の上の範囲と入れる
// 字）、additional は `additionalTextEdits`（届いた順・newText は文書の改行の形・位置は答えを頼んだ
// 版の LSP の位置）、encoding は答えた席の位置の単位。fresh_from は本体より後ろの追加の編集を
// 受ける境（これより前で本体より後ろは古い位置かもしれない・値なしなら本体より後ろは受けない）、
// limit は文書の上限（製品は maximum_document_bytes）。additional は借用で、呼び出しの間だけ
// 有効。公開 aggregate（CPP-003）。
struct CompletionEditRequest
{
    VimBlockEdit main;
    std::span<const LspTextEdit> additional;
    LspPositionEncoding encoding;
    std::optional<Offset> fresh_from;
    std::size_t limit;
};
} // namespace nenenib::core
