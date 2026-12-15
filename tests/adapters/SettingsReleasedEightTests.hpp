#pragma once

#include "EditorSettings.hpp"
#include "SettingsVersionSixTests.hpp"

#include <string_view>

// 1.4.0 が書く settings.v8 の見本と、その読み書きの試験（1.4.0 は v8 を書く最初の公開版・公開で
// v8 の鍵の集合が閉じる・D91 と D129 の形・ADR 0170 の 2026-12-09 の追補・#2296）。
// NibAdapterTests.cpp の長さの上限（CNF-014）のため分けた。数え方は呼び手の expect を借りる（同じ
// 実行の件数に入る）。ファイルに触れない。
namespace nenenib::tests::adapters
{
// 1.4.0 の codec が書く形の settings.v8（公開元は公開の記録に書く）。encode_settings の書式
// （version=8 から clipboard までの 38 行・lsp の行・mapleader・map の行）を、v8 で足した 7 つの
// 鍵（字下げの 5 つ・whichwrap・clipboard）が全部既定でない値・v7 の 4 つと v6 の 9 つの鍵も既定で
// ない値・1.4.0 で足した features の名前（既定オンを切る `no_` の形と既定オフを入れる形）・表に
// 無い言語の命令の行で埋めたバイト列。後の版がこれを読めることを守る。
inline constexpr std::string_view released_v8_settings =
    "version=8\ncolorscheme=ubuntu-aubergine\nfont_family=Cascadia Mono\nfont_size=13.5\n"
    "guide=off\nwrap=on\nui_language=en\nlsp=on\nexplorer=on\nroot=C:\\work\n"
    "features=minimap,indentguides,list,bracketcolors,no_ghosttext,no_idleplay,no_idleplay_pen,"
    "no_dragdrop,no_snippets,no_quicksuggest,quicksuggestvim,no_snippettab,snippettabvim,"
    "no_autoimport\n"
    "ignorecase=on\nsmartcase=on\nrelativenumber=on\n"
    "scrolloff=3\nexplorer_width=320\nautoindent=on\nfinder_preview=right\n"
    "caret_motion=on\ncaret_motion_time=200\ncaret_sparks=on\npane_resize_step=12\n"
    "pane_resize_step_vim=on\nindent_guide_style=plain\nindent_guide_color_count=6\n"
    "indent_guide_highlight_current=off\nindent_guide_width=2\n"
    "list_eol=off\nlist_tab=off\nlist_wide_space=off\nlist_space=all\n"
    "shiftwidth=4\nexpandtab=on\nshiftround=on\nsofttabstop=-1\nsmartindent=on\n"
    "whichwrap=b,s,h,l,<,>,[,]\nclipboard=\n"
    "lsp.cpp.command=C:\\llvm\\clangd.exe --log=error\nlsp.later-lang.command=C:\\x\\ls.exe\n"
    "mapleader=<Space>\nmap.i.jj=!<Esc>\n";

// 1.4.0 の見本の値（v6 の 9 つ・v7 の 4 つ・v8 の 7 つの鍵が既定でない値）。
[[nodiscard]] bool released_v8_values(const core::EditorSettings &settings);
// 1.4.0 の見本の読み・書き戻し・未知の鍵と形の違う値と 2 行目の拒否・版の取り違え・欠けた鍵の補い。
void verify_released_v8_codec(Expect expect);
} // namespace nenenib::tests::adapters
