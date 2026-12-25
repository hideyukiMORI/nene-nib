#pragma once

#include "DisplayWidth.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "TabStop.hpp"

#include <cstddef>
#include <string_view>

namespace nenenib::core
{
class TextBuffer;

// 仮想桁（Vim の virtcol・1 始まり）。行頭からの表示幅で数えるので、code point で数える
// `Column` とは別の型にして混ぜられなくする（CPP-001 / ADR 0034 の決定 2）。Tab の幅は
// 本文が持つ値（TextBuffer::tab_stop）で、描画の Tab の止まりも同じ値を読む（ADR 0045 の
// 2026-12-24 の追補）。
struct VirtualColumn
{
    std::size_t value;
};

[[nodiscard]] constexpr bool operator==(VirtualColumn left, VirtualColumn right) noexcept
{
    return left.value == right.value;
}

[[nodiscard]] constexpr bool operator<(VirtualColumn left, VirtualColumn right) noexcept
{
    return left.value < right.value;
}

// Vim の shiftwidth の既定値（8・ADR 0015 の決定 11）。値は窓の記憶の VimIndent が持ち（#2088・
// ADR 0196 の段 1・保存しない）、engine はこの定数ではなく VimEditorView.indent を読む。
// ここは既定値の名前だけ。
inline constexpr std::size_t vim_shift_width = 8;

// 1 つの code point の表示幅（表は DisplayWidthRange.hpp・Tab はここに来ない）。
[[nodiscard]] DisplayWidth display_width(char32_t value) noexcept;

// 行頭から column 桁（0 始まりの累積）の所に置いた 1 文字が伸ばす桁の数。表は display_width の
// 1 本で、制御文字・書式用文字は display_line の置き換えの長さ（`^M` 2・`<85>` 4・`<200b>` 6）、
// Tab は次の stop の倍数まで（ADR 0034・ADR 0040）。仮想桁の部分和もこれを足す（ADR 0140）。
[[nodiscard]] std::size_t column_advance(char32_t value, std::size_t column, TabStop stop) noexcept;

// `at` にある文字が占める最初の桁と最後の桁。`at` は code point の先頭でなければならない。
// 桁を増やさない文字（結合文字）はどちらも直前の文字と同じ桁になる。
[[nodiscard]] VirtualColumn virtual_column(const TextBuffer &text, Offset at);
[[nodiscard]] VirtualColumn virtual_column_end(const TextBuffer &text, Offset at);

// Vim がキャレットを描く桁＝ curswant が覚える桁。Tab だけは最後の桁で、全角・制御文字・
// 書式用文字は最初の桁（Vim 9.1 で実測・ADR 0034 の決定 3）。
[[nodiscard]] VirtualColumn caret_virtual_column(const TextBuffer &text, Offset at);

// 行頭に置いた文字列が占める桁の数（Tab は tabstop で止まる）。行の長さと、矩形レジスタの
// 1 行が覆う幅をここで数える（ADR 0035 の決定 5）。
[[nodiscard]] std::size_t virtual_width(std::string_view text, TabStop stop) noexcept;
// 本文の行 line の内容が占める桁の数（上の virtual_width と同じ答え）。索引を持つ本文は行を写さず
// 行末の部分和から引く（ADR 0140 の決定 4・矩形の入口 #1198）。
[[nodiscard]] std::size_t line_virtual_width(const TextBuffer &text, LineNumber line);
// 行頭から at までの桁（0 始まり・Vim の getvcol の start）。索引を持つ本文は索引から引き、持たなけ
// れば行頭から at までだけを写して数える（行の残りは読まない）。打鍵ごとに呼ばれる Tab の桁（Vim の
// INSERT の softtabstop と通常モードの Tab・#2250）はこの 1 本を通る。
[[nodiscard]] std::size_t virtual_columns_before(const TextBuffer &text, Offset at);

// 行の文字列の中だけで数える同じ 3 つ。矩形は 1 行につき何度も桁を引くので、行を取り直さずに
// 済むこちらを使う（上の TextBuffer 版もこの 3 本の上に載っている・ARC-001）。stop は行を持つ
// 本文の Tab の幅。
[[nodiscard]] VirtualColumn column_of(std::string_view line, std::size_t byte,
                                      TabStop stop) noexcept;
[[nodiscard]] VirtualColumn column_end_of(std::string_view line, std::size_t byte,
                                          TabStop stop) noexcept;
[[nodiscard]] std::size_t byte_at_column(std::string_view line, VirtualColumn column,
                                         TabStop stop) noexcept;

// 逆引き。その桁を含む文字の先頭を返す。行がそれより短ければ行の内容の終わり（Vim が NUL を
// 置く桁）で、空行なら行頭。欲しい列の着地はこの 1 本だけを通る（ADR 0034 の決定 2）。
// 索引を持つ本文は行を写さず索引から引く（ADR 0140 の決定 4・ADR 0144 の決定 2）。
[[nodiscard]] Offset offset_at_virtual_column(const TextBuffer &text, LineNumber line,
                                              VirtualColumn column);
} // namespace nenenib::core
