#pragma once

#include "DocumentByteLimit.hpp"
#include "Language.hpp"
#include "Offset.hpp"
#include "Selection.hpp"
#include "TextBuffer.hpp"
#include "VimDisplayNavigation.hpp"
#include "VimEmptyText.hpp"
#include "VimIndent.hpp"
#include "VimKeySource.hpp"
#include "VimLayoutView.hpp"
#include "VimMarks.hpp"
#include "VimPatternCaptures.hpp"
#include "VimPatternCase.hpp"
#include "VimRowLanding.hpp"
#include "VimTabs.hpp"
#include "VimViewport.hpp"
#include "VimWhichWrap.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
// Vim の 1 打鍵が読む editor の現在値。本文と選択は借用し、表示領域は値で受ける。
// どれも保存せず、状態の所有者を増やさない（ADR 0019 の決定 1）。表示領域は engine が
// VimStep.viewport_request で求めたときだけ渡す（ADR 0129 の決定 1）。
struct VimEditorView
{
    const TextBuffer &text;
    const Selection &selection;
    std::optional<VimViewport> viewport;
    // 鍵の出どころ（ADR 0046 の決定 2）。controller が再生の中だけ replayed にする。
    VimKeySource source = VimKeySource::typed;
    // タブの本数と今の位置（ADR 0057 の決定 2）。既定はタブ 1 本の今の位置 0。
    VimTabs tabs = VimTabs{0, 1};
    VimLayoutView layout{};
    std::optional<VimDisplayNavigation> navigation = std::nullopt;
    // `gj` `gk` の着地（ADR 0144 の決定 4）。engine が鍵を写す前に画面行の問いで解いて置く。
    std::optional<VimRowLanding> row_landing = std::nullopt;
    // 文書のマーク（ADR 0152 の決定 2）。controller が今の文書の値を貸し、engine は読むだけで、
    // 変えるときは VimStep.marks に新しい値を添える。null にはしない（既定は何も置いていない値）。
    const VimMarks *marks = &no_vim_marks;
    // マークへの移動の着地（決定 3）。`'` `` ` `` の次の鍵で engine が名前を解いて置く。
    std::optional<Offset> mark_landing = std::nullopt;
    // 検索の大小の旗（設定の `ignorecase` `smartcase`・ADR 0032 の追補・#1041）。controller が
    // 設定から置き、`/` `?` の Enter と `*` `#` が新しい検索を解くときに読む。
    VimPatternCase search_case = VimPatternCase::sensitive;
    // 縦の余白（設定の `scrolloff`・#1099・ADR 0019 の追補）。controller が設定から写し、engine は
    // H M L と Ctrl-f / Ctrl-b / Ctrl-d / Ctrl-u の着地を Vim の cursor_correct
    // で寄せるときだけ読む。
    std::size_t scroll_margin = 0;
    // 字下げの写し（設定の `autoindent`・#1086）。controller が設定から写し、engine は INSERT の
    // 改行・`o` `O`・行単位の `c` と、写した字下げを消す鍵（Esc・上下・`Ctrl-o`）と `Ctrl-u` の
    // 止まりで読む。偽なら INSERT の道は今のまま（分岐 1 つ）。
    bool autoindent = false;
    // 字下げの値（'shiftwidth' 'expandtab' 'shiftround'・#2088・ADR 0196 の段 1）。controller が
    // 窓の記憶（EditorState::vim_indent）から写し、engine は `>` `<`（行・VISUAL・矩形）と
    // autoindent の字下げを作り直すときだけ読む。既定は本物の Vim の既定（sw=8・noet・nosr）。
    VimIndent indent{};
    // 'whichwrap' の旗（#2213 の段 1）。controller が窓の記憶（EditorState::vim_whichwrap）の
    // 文字列から写し、engine は左右の鍵と `~` と INSERT の `<Left>` `<Right>` が行の端で隣の行へ
    // 移るかを vim_wraps で読む。既定は本物の Vim の既定（b,s）。
    VimWhichWrap whichwrap = vim_default_which_wrap;
    // 回数なしの `Ctrl-w > < + -` の升の数（設定の `pane_resize_step` と `pane_resize_step_vim`・
    // #1972）。controller が vim_uncounted_pane_cells で置き、既定は本物の Vim と同じ 1。
    std::int32_t uncounted_pane_cells = 1;
    // 回数で本文を増やす編集が守る文書の上限（#1341・ADR 0159 の決定 7）。製品は既定の
    // maximum_document_bytes のまま置き換えず、試験だけが小さな値を置いて境を確かめる（1 GiB を
    // 確保せずに CRLF の数え方を見るため）。
    std::size_t document_limit = maximum_document_bytes;
    // `:s` の群の範囲を引く道の升の数の上限（ADR 0168 の追補
    // 13）。製品は既定のまま、試験だけが小さな
    // 値を置いて「群を引けない当たりは置換全体を断る」を確かめる。
    std::size_t capture_limit = vim_capture_cell_limit;
    // 空の本文の読み方（ADR 0188 の決定 3 (c)）。controller が eol の文書 `\n` の除いた本文を渡す
    // ときだけ one_line にする。本文が空でなければ読まない。
    VimEmptyText empty_text = VimEmptyText::no_lines;
    // 文書の言語（#1000・ADR 0165 の追補 A5）。controller が EditorState::language() を写し、engine
    // は `gc` が行コメントの記号を引くときだけ読む。
    Language language = Language::plain;
    // 文書の名前（`"%`・#769）。controller が今の文書のパスを `:f` と同じ綴り（パスの全体）で
    // 貸し、engine は `"%` を読むときだけ読む。無題の文書は空（`"%` は空のレジスタ）。
    std::string_view file_name{};
};

// 本文に行が 1 つも無いか（Vim の ML_EMPTY・ADR 0188 の決定 3 (c)）。
[[nodiscard]] inline bool vim_has_no_lines(const VimEditorView &view) noexcept
{
    if (view.text.size_bytes() > 0)
    {
        return false;
    }
    switch (view.empty_text)
    {
    case VimEmptyText::no_lines:
        return true;
    case VimEmptyText::one_line:
        return false;
    }
    std::unreachable();
}
} // namespace nenenib::core
