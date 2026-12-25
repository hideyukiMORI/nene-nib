#pragma once

#include "TabStop.hpp"
#include "VirtualColumn.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nenenib::core
{
// Vim の字下げの値（'shiftwidth' 'expandtab' 'shiftround'・#2088・ADR 0196 の段 1 と
// 'smartindent'・#2194）。既定は本物の Vim
// の既定（sw=8・noexpandtab・noshiftround）と同じで、今までの固定の振る舞いのまま。既定の正本は
// 設定（EditorSettings.indent・settings.v8・ADR 0196 の 2026-12-09 の追補）で、controller が
// VimEditorView.indent に写す。engine は読むだけ。shift_width の 0 は Vim と同じく tabstop
// に従う（vim_shift_columns）。文書に効く値は indent_for（IndentOverride.hpp）の答え。
struct VimIndent
{
    std::size_t shift_width = vim_shift_width;
    bool expand_tab = false;
    bool shift_round = false;
    // 'smartindent'（#2194 の段 1・Vim と同じく既定は偽）。読むのは engine の INSERT の改行・
    // `o` `O`・打った `{` `}` `#` だけで、通常モードの Enter は読まない。
    bool smart_indent = false;
    // 'softtabstop'（#1991 の段 B・Vim と同じく既定は 0・負は shiftwidth に従う）。既定は
    // settings.v8 の鍵 `softtabstop` に保存する（ADR 0196 の 2026-12-09 の追補）。
    std::int32_t soft_tab_stop = 0;
    // 'tabstop'（#2463・D185・D186・settings.v9 の鍵 `tabstop`・Vim と同じく既定は 8）。表示と桁は
    // 本文の TextBuffer::tab_stop を読み、EditorState が同じ値に保つ。
    TabStop tab_stop = TabStop::standard();
};

[[nodiscard]] constexpr bool operator==(const VimIndent &left, const VimIndent &right) noexcept
{
    return left.shift_width == right.shift_width && left.expand_tab == right.expand_tab &&
           left.shift_round == right.shift_round && left.smart_indent == right.smart_indent &&
           left.soft_tab_stop == right.soft_tab_stop && left.tab_stop == right.tab_stop;
}

// `>` `<` の 1 段の桁（Vim の get_sw_value）。'shiftwidth' が 0 なら tabstop。
[[nodiscard]] constexpr std::size_t vim_shift_columns(const VimIndent &indent) noexcept
{
    return indent.shift_width == 0 ? indent.tab_stop.columns() : indent.shift_width;
}

// 'softtabstop' の効く幅（Vim の get_sts_value・#1991 の段 B）。負なら 'shiftwidth' の幅、0 なら
// 効かない（INSERT の `<Tab>` は tabstop、`<BS>` は 1 文字）。
[[nodiscard]] constexpr std::size_t vim_soft_tab_columns(const VimIndent &indent) noexcept
{
    if (indent.soft_tab_stop < 0)
    {
        return vim_shift_columns(indent);
    }
    return static_cast<std::size_t>(indent.soft_tab_stop);
}

// 桁 columns の字下げを作り直したバイト数（Vim の set_indent）。noexpandtab は tabstop ごとの
// Tab と残りの空白、expandtab は全部空白。
[[nodiscard]] constexpr std::size_t vim_indent_size(std::size_t columns,
                                                    const VimIndent &indent) noexcept
{
    const std::size_t stop = indent.tab_stop.columns();
    return indent.expand_tab ? columns : columns / stop + columns % stop;
}

// 桁 columns の字下げのバイト列（`>` `<` と autoindent が共用する 1 本・ADR 0196 の決定 4）。
[[nodiscard]] inline std::string vim_indent_text(std::size_t columns, const VimIndent &indent)
{
    if (indent.expand_tab)
    {
        return std::string(columns, ' ');
    }
    const std::size_t stop = indent.tab_stop.columns();
    std::string text(columns / stop, '\t');
    text.append(columns % stop, ' ');
    return text;
}
} // namespace nenenib::core
