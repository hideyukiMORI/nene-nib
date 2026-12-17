#pragma once

#include "Appearance.hpp"
#include "ExDocumentValues.hpp"
#include "FontFamilies.hpp"
#include "VimIndent.hpp"
#include "VimSearchHighlight.hpp"
#include "VimWhichWrap.hpp"

#include <string>

namespace nenenib::core
{
// Ex の評価が読む、設定に載せない窓の状態（OS の明暗と、Vim の状態の hlsearch・incsearch）。
// `:colorscheme` は明暗を、`:set hls!` `invhls` の反転は今の値を、`hls&` `is&` は既定値（値を
// 与えない初期値）を読む（#1525 のレビュー V-1552 の L4）。
struct ExWindowState
{
    Appearance system_appearance;
    VimSearchHighlight highlight = vim_default_highlight;
    bool incsearch = vim_default_incsearch;
    // 'wrapscan'（#1561・Vim と同じく既定は真）。`ws!` `invws` の反転が今の値を読む。
    bool wrapscan = true;
    // 'shiftwidth' 'expandtab' 'shiftround'（#2088・ADR 0196 の段 1）。設定に載せない窓の記憶で、
    // `:set sw?` の問い・`sw+=` の計算・`et!` の反転が今の値を読む。
    VimIndent indent{};
    // 窓が読んだ字体の一覧（読んでいなければ空）。`:set guifont=<名前>` の `:h`
    // を省いた形は、名前が この一覧にあるときだけ受ける（ADR 0150 の 2026-12-01 の追補の決定 7）。
    FontFamilies fonts = FontFamilies::none();
    // 'restorewindow'（Nib だけの option・ADR 0199 の決定 10）。値は window.v1 の restore で、
    // `rsw!` の反転と `rsw?` の問いが今の値を読む。既定は覚える。
    bool restore_window = true;
    // 'whichwrap' の Vim の文字列（#2213 の段 1・保存しない窓の記憶）。`:set ww?` の問いと
    // `ww+=` `ww-=` `ww^=` の計算が今の値を読む。既定は Vim の b,s。
    std::string whichwrap{vim_default_which_wrap_text};
    // 'joinspaces'（#2367・D178・wrapscan と同じく保存しない窓の記憶・Vim と同じく既定は真）。
    // `js!` `invjs` の反転と `js?` の問いが今の値を読む。
    bool joinspaces = true;
    // 今の文書の値（#2355）。`:set ft?` `ff?` `fenc?` `display?` の問いがここから答える。
    ExDocumentValues document{};
};
} // namespace nenenib::core
