#pragma once

#include "Offset.hpp"
#include "VimJumpList.hpp"
#include "VimState.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
class TextBuffer;

// 状態を見るだけの Vim の命令の行（#2193 の段 2・ADR 0197 の 2026-12-16 の追補）。どれも Vim 9.1
// が `:redir` に出す 1 行と同じ字面を作る純関数で、Vim の桁の数（'columns'）は oracle と同じ 80 に
// 固定する。中身は 1 行に切り、レジスタと行の全文を写さない。制御文字は Vim と同じ `^J` `^M`
// （DEL は `^?`）、ほかの表示できない文字は本文の表示と同じ display_line の `<xx>` `<xxxx>`。
inline constexpr std::size_t vim_view_columns = 80;

// 一覧の見出し（Vim の msg_puts_title の行・訳さない）。
inline constexpr std::string_view vim_registers_title = "Type Name Content";
inline constexpr std::string_view vim_jumps_title = " jump line  col file/text";
inline constexpr std::string_view vim_changes_title = "change line  col text";

// `:reg {名前…}` の行（Vim の ex_display）。順は `"` → 0〜9 → a〜z → `-` → `*` `+` → `.` → `:`
// → `%` → `/`（#769）。names が空でなければ、その字の列に含まれる名前だけ（大文字は小文字の名前に
// 当たらない・実測）。空のレジスタは出さない（`".` は一度挿入すれば空の本文でも出す）。`*` `+` は
// clipboard が真のときだけ state.clipboard を読む。file_name は `"%` の本文（無題は空で出さない）。
[[nodiscard]] std::vector<std::string> vim_register_lines(const VimState &state,
                                                          std::string_view names, bool clipboard,
                                                          std::string_view file_name);

// `:ju`（Vim の ex_jumps）と `:changes`（ex_changes）の行。ジャンプの列は vim_jumps_cleaned で
// 片付けてから並べ、今の位置が末尾の後ろなら最後に `>` だけの行。
[[nodiscard]] std::vector<std::string> vim_jump_lines(const VimJumpList &jumps,
                                                      const TextBuffer &text);
[[nodiscard]] std::vector<std::string> vim_change_lines(const VimJumpList &changes,
                                                        const TextBuffer &text);

// `:f`（引数なし）と `Ctrl-G` の 1 行（Vim の fileinfo・'ruler' はオフの形）。name は文書の
// パス（無題は値なし）。
[[nodiscard]] std::string vim_file_information(std::optional<std::string_view> name, bool modified,
                                               const TextBuffer &text, Offset caret);

// `:as` と `ga` の 1 行（Vim の do_ascii・Nib は二重字を持たないので Digr の形は無い）。
[[nodiscard]] std::string vim_ascii_information(const TextBuffer &text, Offset caret);
} // namespace nenenib::core
