#pragma once

#include "IndentReform.hpp"
#include "LineNumber.hpp"
#include "RetabFailure.hpp"
#include "TabStop.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
class TextBuffer;

// 字下げと空白の並びを Tab ⇔ 空白に作り直す純関数（#2231・ADR 0196 の 2026-12-09 の追補）。
// Tab の止まりは呼び手が渡す（文書に効く Tab の幅・#2463）。

// `:retab` が読む前と作り直す後の Tab の幅（`:retab N` は後ろが N・ほかは同じ値）。
using RetabStops = std::pair<TabStop, TabStop>;

// Vim の `:retab` `:retab!` の 1 行（Vim の ex_retab）。桁は stops.first で数え、stops.second の
// Tab で作り直す（`:retab N`・Vim 9.1 の実測）。行の中の空白の並び
// （行頭・行の途中・行末）のうち、Tab を含む並び（bang なら 2 つ以上の空白だけの並びも）を、
// expand_tab なら全部空白、そうでなければ Tab と残りの空白で同じ桁に作り直す。Vim が行を置き換える
// （u_save する）なら置き換えた行で、元と同じバイト列のこともある（Vim は同じでも置き換えて変更に
// 数える・実測）。触らない行は値なし。
[[nodiscard]] std::optional<std::string> vim_retabbed_line(std::string_view line, bool bang,
                                                           bool expand_tab, RetabStops stops);

// 行 line の行頭の空白と Tab の列（窓を足しながら読む・行の全体が空白なら行の全体）。行の残りは
// 写さない（巨大な行でも字下げの分だけ）。F1 の操作と通常モードの Tab / Shift+Tab / Backspace
// （#2250）が共用する 1 本。
[[nodiscard]] std::string leading_indent(const TextBuffer &text, LineNumber line);

// 行頭の字下げ indent（空白と Tab だけの列）の段の数と余りの空白の数（F1 の操作の数え方の 1 本・
// #2231 のレビュー M1 の裁定）。Tab は位置に依らず 1 つで 1 段、空白は並びの位置に依らず全部の数を
// width（字下げの幅・0 は 1 として読む）で割った商が段で余りが空白。
[[nodiscard]] std::pair<std::size_t, std::size_t> indent_levels(std::string_view indent,
                                                                std::size_t width);

// 行頭の字下げ indent を reform の形に作り直した列。段と余りは indent_levels の 1 本で数え、tabs は
// 段の数の Tab と余りの空白、spaces は段 × 幅 ＋ 余りの空白。どちらも 2 回掛けても変わらず、
// spaces と tabs を行き来しても段の数を保つ。字下げの幅と Tab の表示の幅（tabstop）が違えば見た目の
// 桁は変わり得る。
[[nodiscard]] std::string indent_reformed(std::string_view indent, IndentReform reform);

// lines（最初の行と最後の行）の字下げを reform に作り直す編集の列（F1 の操作）。変わる行だけを
// 上から並べ、range は行頭の字下げの区間（今の本文の座標）。行の途中の Tab と空白には触らない。
// 行は 1 つずつ字下げの窓だけを読む（全文を写さない）。作り直した後の文書が limit を超えるなら
// too_large。
[[nodiscard]] std::expected<std::vector<VimBlockEdit>, RetabFailure>
indent_reform_edits(const TextBuffer &text, std::pair<LineNumber, LineNumber> lines,
                    IndentReform reform, std::size_t limit);
} // namespace nenenib::core
