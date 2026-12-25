#pragma once

#include "IndentShift.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "RetabFailure.hpp"
#include "Selection.hpp"
#include "VimBlockEdit.hpp"
#include "VimIndent.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
class TextBuffer;

// 通常モード（Vim でないモード）の Tab / Shift+Tab / Backspace の字下げ（#2250・ADR 0196 の
// 2026-12-10 の追補 #2250）。VS Code の TabOperation・ShiftCommand・DeleteOperations.deleteLeft
// （editor.useTabStops）を、Nib の値に当てて写す。VS Code の tabSize（Tab の表示の幅）は Nib の
// tab_stop（文書に効く Tab の幅・#2463）、indentSize は
// vim_shift_columns（字下げの幅）、insertSpaces は expand_tab。値は Vim のモードと同じ VimIndent の
// 1 組（正本は settings.v8）。

// 選択の掛かる行（VS Code の ShiftCommand と行コメントの切り替え #2150 の共用の 1 本）。選択が
// 無ければキャレットの行。選択の終わりが 2 行目以降の行頭なら、その行は含めない。
[[nodiscard]] std::pair<LineNumber, LineNumber> ordinary_selected_lines(const TextBuffer &text,
                                                                        Selection selection);

// 選択なしの Tab と、1 行の中の選択の Tab が入れる空白の数（VS Code の _replaceJumpToNextIndent）。
// column は入れる所（選択の始まり）の 0 始まりの桁。expand_tab のときだけ呼ぶ（Tab で字下げなら
// Tab の 1 文字・今のまま）。
[[nodiscard]] std::size_t ordinary_tab_spaces(std::size_t column, const VimIndent &indent) noexcept;

// 空白と Tab だけの行（空の行も）で、選択なしの Tab が行の全体を置き換える字下げ（VS Code の
// TabOperation の空の行の枝・言語の字下げの規則が無い形）。expand_tab で、行が 1 段の空白で
// 始まらないときだけ 1 段の空白（字下げの幅の数）。ほかは値なし（次の止まりまでの空白を入れる）。
[[nodiscard]] std::optional<std::string> ordinary_blank_line_indent(std::string_view line,
                                                                    const VimIndent &indent);

// lines の行の字下げを 1 段動かす編集の列（VS Code の ShiftCommand・useTabStops）。上から並べ、
// range は行頭の字下げの区間（今の本文の座標）。字下げの桁を止まりへ丸めて 1 段動かし
// （shifted_columns の丸めの 1 本）、作り直しは vim_indent_text の 1 本。止まりの幅は expand_tab
// なら字下げの幅、そうでなければ Tab の幅で、Tab で字下げなら Tab だけの列になる。
// shallower は空の行と字下げの無い行を飛ばし、deeper は 2 行以上なら空の行を飛ばす。作り直した後の
// 文書が limit を超えるなら too_large。
// 動かす向きと字下げの値の組。
using OrdinaryShift = std::pair<IndentShift, VimIndent>;
[[nodiscard]] std::expected<std::vector<VimBlockEdit>, RetabFailure>
ordinary_shift_edits(const TextBuffer &text, std::pair<LineNumber, LineNumber> lines,
                     const OrdinaryShift &request, std::size_t limit);

// edits（ordinary_shift_edits の列）を写した後の選択（VS Code の追跡の規則と ShiftCommand の
// computeCursorState）。選択が無く、キャレットの行が空白と Tab だけで編集があれば、キャレットは
// 作り直した字下げの終わり。
[[nodiscard]] Selection ordinary_shifted_selection(const TextBuffer &text, Selection selection,
                                                   std::span<const VimBlockEdit> edits);

// expand_tab の Backspace が消す区間（VS Code の getDeleteLeftRange の useTabStops の枝）。
// キャレットが行頭でなく行頭の字下げの中（字下げの直後も含む）にあれば、前の字下げの止まりに
// いちばん近い字の境から caret まで。当たらない（字下げの外・区間が空）なら値なし（1 文字消し）。
[[nodiscard]] std::optional<OffsetRange>
ordinary_indent_erased(const TextBuffer &text, Offset caret, const VimIndent &indent);
} // namespace nenenib::core
