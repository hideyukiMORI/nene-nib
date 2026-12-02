#pragma once

#include "EditorSettings.hpp"
#include "SettingsVersionSixTests.hpp"

#include <string_view>

// 1.3.0 が書く settings.v7 の見本と、その読み書きの試験（1.3.0 は v7 を書く最初の公開版・公開で
// v7 の鍵の集合が閉じる・hide の決め 2026-12-02・ADR 0170 と ADR 0193 の 2026-11-24 の追補・
// #2111）。NibAdapterTests.cpp の長さの上限（CNF-014）のため分けた。数え方は呼び手の expect を
// 借りる（同じ実行の件数に入る）。ファイルに触れない。
namespace nenenib::tests::adapters
{
// 1.3.0 の codec が書く形の settings.v7（公開元は公開の記録に書く）。encode_settings の書式
// （version=7 から list_space までの 31 行・lsp の行・mapleader・map の行）を、v7 で足した
// 不可視文字の 4 つの鍵が全部既定でない値・v6 で足した 9 つの鍵も既定でない値・features の 4 つの
// 名前・表に無い言語の命令の行で埋めたバイト列。後の版がこれを読めることを守る。
inline constexpr std::string_view released_v7_settings =
    "version=7\ncolorscheme=ubuntu-aubergine\nfont_family=Cascadia Mono\nfont_size=13.5\n"
    "guide=off\nwrap=on\nui_language=en\nlsp=on\nexplorer=on\nroot=C:\\work\n"
    "features=minimap,indentguides,list,bracketcolors\nignorecase=on\nsmartcase=on\n"
    "relativenumber=on\n"
    "scrolloff=3\nexplorer_width=320\nautoindent=on\nfinder_preview=right\n"
    "caret_motion=on\ncaret_motion_time=200\ncaret_sparks=on\npane_resize_step=12\n"
    "pane_resize_step_vim=on\nindent_guide_style=plain\nindent_guide_color_count=6\n"
    "indent_guide_highlight_current=off\nindent_guide_width=2\n"
    "list_eol=off\nlist_tab=off\nlist_wide_space=off\nlist_space=all\n"
    "lsp.cpp.command=C:\\llvm\\clangd.exe --log=error\nlsp.later-lang.command=C:\\x\\ls.exe\n"
    "mapleader=<Space>\nmap.i.jj=!<Esc>\n";

// 1.3.0 の見本の値（v6 の 9 つと v7 の 4 つの鍵が既定でない値）。
[[nodiscard]] bool released_v7_values(const core::EditorSettings &settings);
// 1.3.0 の見本の読み・書き戻し・未知の鍵と形の違う値と 2 行目の拒否・版の取り違え・欠けた鍵の補い。
void verify_released_v7_codec(Expect expect);
} // namespace nenenib::tests::adapters
