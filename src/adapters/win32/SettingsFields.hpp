#pragma once

#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
// 版付き設定の直列化 DTO。domain へ変換した後は保持しない（ARC-009）。
struct SettingsFields
{
    std::optional<std::string_view> version;
    std::optional<std::string_view> colorscheme;
    std::optional<std::string_view> font_family;
    std::optional<std::string_view> font_size;
    std::optional<std::string_view> guide;
    std::optional<std::string_view> wrap;
    // v4 だけの鍵（ADR 0170 の決定 3）。
    std::optional<std::string_view> ui_language;
    std::optional<std::string_view> lsp;
    std::optional<std::string_view> explorer;
    std::optional<std::string_view> root;
    std::optional<std::string_view> features;
    // 検索の大小（#1041・v4 の鍵に足す。v4 は未公開なので版は上げない）。
    std::optional<std::string_view> ignorecase;
    std::optional<std::string_view> smartcase;
    // 行番号の相対表示と追従の余白（#1041・同じく v4 の後から足した鍵）。
    std::optional<std::string_view> relativenumber;
    std::optional<std::string_view> scrolloff;
    // エクスプローラーの面の幅（ADR 0162 の追補・施主決定 D78・同じく後から足した鍵）。
    std::optional<std::string_view> explorer_width;
    // v5 だけの鍵（ADR 0170 の 2026-11-16 の追補）。INSERT の字下げの写し（#1086）。
    std::optional<std::string_view> autoindent;
    // v5 だけの鍵。探して見る面のプレビュー欄の置き方（ADR 0189 の決定 1）。
    std::optional<std::string_view> finder_preview;
    // v6 だけの鍵。キャレットの動きのオン・オフと時間（ADR 0192 の決定 1）。
    std::optional<std::string_view> caret_motion;
    std::optional<std::string_view> caret_motion_time;
    // v6 だけの鍵。打ったときの粒のオン・オフ（ADR 0192 の追補・#1979）。
    std::optional<std::string_view> caret_sparks;
    // v6 だけの鍵。枠の「広げる / 狭める」の 1 回分と、Vim の鍵もそれに従うか（#1972）。
    std::optional<std::string_view> pane_resize_step;
    std::optional<std::string_view> pane_resize_step_vim;
    // v6 だけの鍵。インデントガイドの形（ADR 0193 の決定 4）。
    std::optional<std::string_view> indent_guide_style;
    std::optional<std::string_view> indent_guide_color_count;
    std::optional<std::string_view> indent_guide_highlight_current;
    std::optional<std::string_view> indent_guide_width;
    // v7 だけの鍵。不可視文字の種類ごとのスイッチ（ADR 0193 の 2026-11-24 の追補 2・#1977）。
    std::optional<std::string_view> list_eol;
    std::optional<std::string_view> list_tab;
    std::optional<std::string_view> list_wide_space;
    std::optional<std::string_view> list_space;
    // v8 だけの鍵。Vim の字下げの 5 つと whichwrap と clipboard（ADR 0170 の 2026-12-09 の追補）。
    std::optional<std::string_view> shiftwidth;
    std::optional<std::string_view> expandtab;
    std::optional<std::string_view> shiftround;
    std::optional<std::string_view> softtabstop;
    std::optional<std::string_view> smartindent;
    std::optional<std::string_view> whichwrap;
    std::optional<std::string_view> clipboard;
    // v9 だけの鍵。Tab の幅と初回の問いの答え（ADR 0170 の 2026-12-23 の追補・#2457）。
    std::optional<std::string_view> tabstop;
    std::optional<std::string_view> vim_keys;
    // `lsp.<language>.command` の行（鍵の中の言語の名前と値・読んだ順）。
    std::vector<std::pair<std::string_view, std::string_view>> lsp_commands;
    // Vim の `map.<modes>.<lhs>` の行（鍵の全体と値・ファイルの中の順）と `mapleader`
    // （ADR 0176 の決定 1）。
    std::vector<std::pair<std::string_view, std::string_view>> maps;
    std::optional<std::string_view> mapleader;
};
} // namespace nenenib::adapters::win32
