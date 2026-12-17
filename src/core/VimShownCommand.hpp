#pragma once

#include "Selection.hpp"
#include "TextBuffer.hpp"
#include "VimKey.hpp"
#include "VimState.hpp"

#include <cstddef>
#include <span>
#include <string>

namespace nenenib::core
{
// Vim の showcmd の欄の字数（Vim 9.1 の SHOWCMD_COLS・実測）。打ちかけの鍵は後ろの 10 バイトを
// 残し、VISUAL の大きさは前の 10 バイトで切る。
inline constexpr std::size_t vim_shown_command_bytes = 10;

// Vim の 'showcmd' の字（#2356・D159・D170 の (4)(5)）。NORMAL と VISUAL の打ちかけの鍵を Vim と
// 同じ書き方（`2d` `"a` `^W` `<20>`）で、engine の待ちの状態（回数・レジスタ・オペレータ・
// 1 鍵の待ち）と、`map` の左辺を待っている鍵（map_pending）から作る。打った鍵の別の覚えは持たない。
// 打ちかけの鍵が無い VISUAL は選択の大きさ（1 行の中は Vim の 1 文字の数で、バイトの数が違えば
// `文字-バイト`・複数行と行単位は行数・矩形は `{行}x{桁}`）。text と selection は Vim のモードが
// 見る本文と選択。INSERT と待ちの無い NORMAL は空（frame は空なら何も描かない）。
// 限界: engine は回数を積で持つので、`"{name}` の前後の回数の後にオペレータを打った形
// （`2"a3d`）は積の `"a6d` と出る（Vim は打ったとおり `2"a3d`）。
[[nodiscard]] std::string vim_shown_command(const VimState &state, const TextBuffer &text,
                                            const Selection &selection,
                                            std::span<const VimKey> map_pending);

// 1 つの鍵の showcmd の書き方（Vim の transchar と add_to_showcmd・実測）。制御文字は `^W`、
// 空白は `<20>`、DEL は `^?`、矢印などの特別な鍵は Vim の端末の名前（`ku` `kb` `@7`）。
// 確定した検索（VimSearchPattern）は鍵ではないので空。
[[nodiscard]] std::string vim_shown_key(const VimKey &key);
} // namespace nenenib::core
