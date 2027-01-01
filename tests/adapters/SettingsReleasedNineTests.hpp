#pragma once

#include "EditorSettings.hpp"
#include "SettingsVersionSixTests.hpp"

#include <string_view>

// 1.5.0 が書く settings.v9 の見本と、その読み書きの試験（1.5.0 は v9 を書く最初の公開版・公開で
// v9 の鍵の集合が閉じる・D91 と D129 の形・ADR 0170 の 2026-12-23 の追補・#2593）。
// NibAdapterTests.cpp の長さの上限（CNF-014）のため分けた。数え方は呼び手の expect を借りる（同じ
// 実行の件数に入る）。ファイルに触れない。
namespace nenenib::tests::adapters
{
// 1.5.0 の codec が書く形の settings.v9（公開元は公開の記録に書く）。1.4.0 の v8 の見本の値に、v9
// で 足した 2 つの鍵（tabstop・vim_keys）の既定でない値と、1.5.0 で足した features
// の名前（既定オンを 切る `no_` の形と既定オフを入れる形・打鍵の音の種類は 1 つ）を重ねて
// encode_settings に書かせた バイト列。後の版がこれを読めることを守る。
inline constexpr std::string_view released_v9_settings =
    "version=9\ncolorscheme=ubuntu-aubergine\nfont_family=Cascadia Mono\nfont_size=13.5\n"
    "guide=off\nwrap=on\nui_language=en\nlsp=on\nexplorer=on\nroot=C:\\work\n"
    "features=minimap,indentguides,list,bracketcolors,no_ghosttext,no_idleplay,no_idleplay_pen,"
    "no_dragdrop,no_snippets,no_quicksuggest,quicksuggestvim,no_snippettab,snippettabvim,"
    "no_autoimport,no_autoread,no_showcmd,no_emmet,no_emmettab,emmetmarkdown,emmetstrict,"
    "emmetfirst,no_closetag,emmetjsx,no_emmetvue,no_emmetsvelte,typewriter,typewriter_electric\n"
    "ignorecase=on\nsmartcase=on\nrelativenumber=on\n"
    "scrolloff=3\nexplorer_width=320\nautoindent=on\nfinder_preview=right\n"
    "caret_motion=on\ncaret_motion_time=200\ncaret_sparks=on\npane_resize_step=12\n"
    "pane_resize_step_vim=on\nindent_guide_style=plain\nindent_guide_color_count=6\n"
    "indent_guide_highlight_current=off\nindent_guide_width=2\n"
    "list_eol=off\nlist_tab=off\nlist_wide_space=off\nlist_space=all\n"
    "shiftwidth=4\nexpandtab=on\nshiftround=on\nsofttabstop=-1\nsmartindent=on\n"
    "whichwrap=b,s,h,l,<,>,[,]\nclipboard=\ntabstop=4\nvim_keys=windows\n"
    "lsp.cpp.command=C:\\llvm\\clangd.exe --log=error\nlsp.later-lang.command=C:\\x\\ls.exe\n"
    "mapleader=<Space>\nmap.i.jj=!<Esc>\n";

// 1.5.0 の見本の値（v6〜v9 の鍵と features の名前が既定でない値）。
[[nodiscard]] bool released_v9_values(const core::EditorSettings &settings);
// 1.5.0 の見本の読み・書き戻し・未知の鍵と形の違う値と 2 行目の拒否・版の取り違え・欠けた鍵の補い。
void verify_released_v9_codec(Expect expect);
} // namespace nenenib::tests::adapters
