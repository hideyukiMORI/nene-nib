#pragma once

#include "EditHistory.hpp"
#include "TextBuffer.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::application
{
// 保存時点（か開いた時点）の本文（ADR 0202 の決定 4）。今の本文に、履歴の単位を本文の位置
// （content_position）が saved に戻るまで逆向き（か前向き）に当てて作る。写しを新しく持たず、比べの
// ときだけ作って捨てる。saved が値なし（redo の列が切られて保存時点に戻れない）か、履歴の端で
// 届かなければ値なし（呼び手は「違う」と見る）。段 1 で使うのは保存の前の確かめの中身の比べだけ。
[[nodiscard]] std::optional<core::TextBuffer> saved_text_of(const core::TextBuffer &text,
                                                            const core::EditHistory &history,
                                                            std::optional<std::size_t> saved);
} // namespace nenenib::application
