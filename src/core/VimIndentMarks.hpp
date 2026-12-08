#pragma once

#include <cstddef>

namespace nenenib::core
{
// INSERT の字下げの印（#2194 の段 1・Vim の edit.c の can_si・did_si・can_si_back・old_indent と、
// ins_shift が読む直前の鍵 lastc の `0` `^`）。どの値も単独で妥当な公開 aggregate。
// can_adjust は 'smartindent' が開いた行にまだ何も打っていない印（`}` `#` が字下げを直す）、
// indented はその行を 'smartindent' が 1 段深くした印（`{` が 1 段戻す）、can_back は `O` が
// 開いた行の印（`{` が前の行の字下げまで戻す）。立てるのは改行・`o` `O` の 1 か所（opened_indent）
// で、打った文字・消す鍵・`Ctrl-t` `Ctrl-d`・移動は消す（auto_indent_noted の 1 か所）。
// second_line は次の改行の新しい行の字下げが 0 のときに使う桁（`#` と `^ Ctrl-d` が覚え、改行が
// 使って 0 に戻す）。last_typed は直前に打った文字（打った文字の鍵でなければ 0）。INSERT を離れたら
// 全部消える（vim_resting_from は持ち越さない）。
struct VimIndentMarks
{
    bool can_adjust = false;
    bool indented = false;
    bool can_back = false;
    std::size_t second_line = 0;
    char32_t last_typed = 0;
};
} // namespace nenenib::core
