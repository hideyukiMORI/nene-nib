"""Differential fuzzing of Nib's Vim against the real Vim 9.1 (Issue #954).

A design-seat tool, like eng/verify-window.py: CI and eng/check.ps1 never call it, because it needs
Vim on the machine. From a fixed seed it writes `--count N` random cases (a buffer and a key
sequence), measures each one with the oracle's `measure` (eng/vim-oracle.py: `probe_script` and
`run_vim` under `-u NONE -es`, imported, never changed), replays the measured cases through the
replayer `nib_vim_replay` (tests/unit/VimReplayMain.cpp, the same path as `verify_vim_fixture`), and
compares the five values the fixtures compare: the buffer, `line`, `column`, and the unnamed
register's text and kind. With `--change` the oracle also measures Vim's change marks (the
fixture's `change`: `&modified`, whether `b:changedtick` and `undotree().seq_cur` moved) and the
replayer compares them too (Issue #1440, ADR 0181).

The key grammar is `WORDS`, the one table of generator units at the top of this file. Every word
leaves Vim in NORMAL mode (an insert ends with `<Esc>`, a VISUAL selection with an operator or
`<Esc>`), because the oracle refuses keys that do not. The table holds only keys Nib handles and the
oracle can observe: no `"+ "*` (the real clipboard), no `q` / `@` (recording does not work inside
`:normal`), no `u` / `<C-r>` (the oracle's `:normal!` is one undo unit), no viewport keys before
generator 5 (`H M L <C-d> <C-u> <C-f> <C-b> <C-e> <C-y> z… gj gk g0 g$ gm gM <PageUp> <PageDown>`), no tabs,
windows, Ex or Ctrl+P and no keys Nib does not take yet (`R s S`). The generator does not make
VISUAL `<C-a> <C-x> g<C-a> g<C-x>` yet, only the NORMAL `{n}<C-a>` `{n}<C-x>`, and no INSERT `<Up>`
`<Down>` or `<Del>`.

Generator 4 (Issue #1135) adds keys inside INSERT: `<Left>` `<Right>` `<Home>` `<End>` between two inserted texts
(Vim's `stop_arrow` starts a new insert, so `.` repeats only the part after the arrow) and `<BS>`
(the oracle's `backspace=indent,eol,start` deletes before the insert's start, and `0i<BS>` at a line
start joins the line with the one above). After one of these words `.` is picked with sixteen times
its weight (`ARROW_WORDS`). It also adds `{n}gI` (#1032).

Generator 5 (Issue #1224) measures the viewport. Its buffer is 30 to 60 numbered short lines (no
wrapping: the oracle's window is `nowrap` and the replayer has no layout, so a logical line is a
screen row), and each case draws from its seed a window (`visible_lines` 8 to 12, `first_visible`,
and a start `line` / `column` inside the window and its margin) and `set scrolloff=0|2|3`. The
oracle measures it through the fixtures' viewport probe (`--not-a-term`, `resize`), and the replayer
places the same window with `arrange_vim_viewport` (the fixtures' path), types `:set so=N`, and also
compares `first_visible` and `scroll` (Vim's 'scroll'). `WORDS_5` adds the screen words `H M L zt zz
zb z<CR> z. z- z+ z^ <C-d> <C-u> <C-f> <C-b> <PageUp> <PageDown>` (with counts; a `z` count is a line
number) and `d y v` with `H M L`, mixed into generator 4's words. `<C-e>` `<C-y>` are not in Nib or in
the key notation table yet, so they stay out. The shrinker deletes only words in generator 5 (deleting
a line would move the window). Generators 3 and 4 never reach this table or its draws.

Generator 6 (Issue #1353) adds the keys that came after generator 5: `<C-e>` `<C-y>` (#1232), the
paragraph and sentence motions `{` `}` `(` `)` (#1316) alone and with `d y c v V`, `<Del>` (#1325) in
NORMAL, VISUAL and INSERT and in a count (`12<Del>x` is `1x`), and a register with counts on both
sides of it (`2"a3dd` `"a2p` `2"ayy` `2"a3.`, #1319). The counts of `<C-e>` `<C-y>` `{ } ( )` reach 40,
past the end of the 30 to 60 lines (`LONG_COUNTS`); no count goes past 200 (#1341: a huge `@` or `p`
count is not measured). Half of its buffers are generator 5's numbered lines, the other half prose
(`generate_prose_text`): paragraphs split by one or two empty lines (sometimes a line of blanks, which
is not a split, or a `.PP` macro line, which is), of sentences that end with `.` `!` `?` and closing
`) ] " '`, or with the full-width `。` `！` `？` and `」` `）` (not sentence ends to Vim). It keeps
generator 5's window and draws, and counts `dS` `yS` `vS` (and the new paragraph words) as jumps while
generating (#1233). It never makes `[` or `]` (#1342: Nib refuses every `[` key, so each case would be
the same known difference), `"+` `"*`, `q` or a macro. With generator 6, `DEFAULT_KNOWN` sorts the
differences that have an open Issue (#1310 #1344) or that Nib keeps on purpose (#1483) as known
unless `--no-known-defaults`: #1310 only for a shrunk case of exactly a `<C-e>` / `<C-y>` word and
one word after it that differs on `first_visible`; #1483 only for a shrunk case of exactly a `zb` /
`z-` word (no count, or the caret's line) whose top lands on line 1 short of a full window and one
`<C-b>` `<C-y>` (`scrolloff` above 0) `<C-f>` `L` `M` after it. `summary.md` lists each rule's known cases with their minimal keys.

The buffer has 1 to 12 lines mixing ASCII words, spaces, tabs, bracket and quote pairs, punctuation,
Japanese (kana, kanji, full-width letters), empty lines and trailing spaces. It never ends with a
newline and never holds a CR. Generator 4 adds a combining acute (`e` U+0301), a combining voiced
mark (`か` U+3099), a variation selector (`⚠` U+FE0F), a ZWJ sequence (a family emoji), a flag (two
regional indicators) and lines that end with a full-width character, to the buffer and to the
inserted texts (ADR 0053: a Vim character is a code point and the zero-width ones after it; a ZWJ
sequence and a flag are several characters). `{c}` (the `f t r` character) never takes a
zero-width code point alone from the buffer.

`--generator 3` keeps generator 3's tables and draws, so its seeds give the same cases as before
(the new rows sit at the end of each table and generator 3 leaves them out). Each run writes the
generated cases to `<out>/cases.json`.

Some words depend on what came before them (Issue #963, generator 2): `''` and `` ` ` `` only after
a jump (the oracle's `-es` Vim starts on the last line, the user's Vim on line 1, #962), `n` `N` only
after `/ ? * #`, a read of `"1`..`"9` (`p` `P`) only after an unnamed `dd` or `cc`, and `'a` `` `a ``
only after `ma`. `d y v` with `H M L` (`dS yS vS`) are jumps too (Vim's `nv_scroll` sets the
previous context mark), but only the dependency check (the shrinker) counts them; the generator
draws with the set before them so that generator 5's seeds keep their cases (#1233). The generator
picks each word from the words the state so far allows, and the shrinker keeps only candidates
whose words still hold. `--exclude WORD...` drops words from the
table by name; `--known ISSUE:WORD,WORD` (repeatable) counts a difference whose words (the minimal
ones with `--shrink`) include one of those words as known under that Issue instead of new. A known
name may also be a text object (`aB` `i(`), which matches a `dobj` `cobj` `yobj` `v` word holding it.

A case the oracle refuses (`ValueError`: not NORMAL at the end, or `RuntimeError`: Vim failed or
timed out) is counted as rejected and dropped. `rejected.json` keeps its keys, the word whose prefix
first makes the oracle refuse, and Vim's error lines (a second run of the same probe with `-V1`,
because the `-es` run writes nothing to stderr); `summary.md` counts the refusals by that word. Every difference is written to `<out>/mismatches.json`
with `name` / `text` / `keys` first, so those three keys copy into tests/vim/fixtures.json as they
are, followed by the oracle's and Nib's values. `--shrink` deletes words from the keys and lines from
the buffer while both Vim and the replayer still disagree on one of the same fields, and records the
smallest case under `minimal`. `<out>/summary.md` holds the counts (generated, rejected, matched,
mismatched), the differences by word kind, and the new differences folded by their word sequence
(the minimal one when shrunk): one line per sequence with its count and names, and the details of
only the first case of each (#1233).

`--seeds A-B` runs the seeds A..B one after another, each into `<out>/seed-N/` as `--seed` would,
and writes the totals and the new differences, folded the same way, to `<out>/summary.md`.

`--from-fixtures N` is the replayer's self-check: it measures the first N tests/vim/fixtures.json
cases without settings, viewport or register, the first N cases with settings only (the replayer
types each line `replayed_settings` keeps before the keys, #1626), the first N viewport cases with
`scrolloff` 0 and the first N with `scrolloff` above 0 (only `set scrolloff=` as settings, no
register, only the four window keys the replayer carries), through the same oracle and expects
every one `ok`. A fixture that types `<div>` as text is named in `LITERAL_NAMES` (#2492).

Usage:
    python eng/vim-fuzz.py --count 300 --seed 1 --out D:/NeNeNib/outputs/<date>/vim-fuzz-seed1 --shrink
    python eng/vim-fuzz.py --seeds 1-5 --count 300 --shrink --known 781:~,g~ --out D:/NeNeNib/outputs/<date>/vim-fuzz-seeds
    python eng/vim-fuzz.py --from-fixtures 50 --out D:/NeNeNib/outputs/<date>/vim-fuzz-fixtures
    python eng/vim-fuzz.py --generator 5 --seeds 1-5 --count 300 --shrink --out D:/NeNeNib/outputs/<date>/vim-fuzz-gen5
    python eng/vim-fuzz.py --generator 6 --seeds 1-10 --count 300 --shrink --out D:/NeNeNib/outputs/<date>/vim-fuzz-gen6

Python standard library only. Nothing here reads the clock or the environment; the order of the
cases is the seed's order (no parallelism).
"""

from __future__ import annotations

import argparse
from collections import Counter
import importlib.util
import json
from pathlib import Path
import random
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_REPLAY = ROOT / "build" / "nib_vim_replay.exe"
FIELDS = ("text", "line", "column", "register", "register_kind")
# 生成器 5 の件（viewport つき）が加えて比べる欄（#1224）。
VIEWPORT_FIELDS = ("first_visible", "scroll")
# 再生器の viewport の 6 欄が運ぶ鍵（`--from-fixtures` はこれだけの fixture を測る・#1233）。
VIEWPORT_KEYS = frozenset(("visible_lines", "first_visible", "line", "column"))

# 語の表（生成器の単位・Issue #954 の 2）。1 行が 語の種類・重み・鍵の型。型の `{…}` は
# expand_word が埋める: {n} 省略できる回数 / {N} 行の番号 / {P} 割合 / {B} 桁 / {c} 1 文字 /
# {r} レジスタの接頭辞 / {m} オペレータの移動 / {o} テキストオブジェクト / {i} 挿入する本文 /
# {p} 検索の pattern / {k} マークの名前 / {v} VISUAL の中の移動 / {w} 文字単位 VISUAL の中の移動か
# テキストオブジェクト。どの語も NORMAL で終わる。
WORDS = (
    ("h", 3, "{n}h"), ("j", 3, "{n}j"), ("k", 3, "{n}k"), ("l", 3, "{n}l"),
    ("0", 2, "0"), ("^", 2, "^"), ("$", 2, "{n}$"), ("g_", 1, "{n}g_"), ("g^", 1, "g^"),
    ("w", 3, "{n}w"), ("b", 3, "{n}b"), ("e", 3, "{n}e"), ("W", 2, "{n}W"), ("B", 2, "{n}B"),
    ("E", 2, "{n}E"), ("ge", 2, "{n}ge"), ("gE", 1, "{n}gE"),
    ("gg", 1, "gg"), ("G", 1, "G"), ("NG", 1, "{N}G"), ("Ngg", 1, "{N}gg"), ("N%", 1, "{P}%"),
    ("N|", 1, "{B}|"), ("f", 3, "{n}f{c}"), ("F", 2, "{n}F{c}"), ("t", 2, "{n}t{c}"),
    ("T", 2, "{n}T{c}"), (";", 2, "{n};"), (",", 1, "{n},"), ("%", 2, "%"), ("-", 1, "{n}-"),
    ("+", 1, "{n}+"), ("<CR>", 1, "{n}<CR>"), ("<NL>", 1, "{n}<NL>"), ("<Space>", 1, "{n}<Space>"),
    ("<BS>", 1, "{n}<BS>"), ("<Home>", 1, "<Home>"), ("<End>", 1, "<End>"), ("_", 1, "{n}_"),
    ("d", 4, "{r}{n}d{m}"), ("c", 3, "{r}{n}c{m}{i}<Esc>"), ("y", 3, "{r}{n}y{m}"),
    ("dobj", 3, "{r}d{o}"), ("cobj", 2, "{r}c{o}{i}<Esc>"), ("yobj", 2, "{r}y{o}"),
    ("dd", 3, "{r}{n}dd"), ("cc", 2, "{r}{n}cc{i}<Esc>"), ("yy", 3, "{r}{n}yy"),
    ("D", 2, "{r}{n}D"), ("C", 2, "{r}{n}C{i}<Esc>"), ("Y", 2, "{r}{n}Y"),
    ("x", 3, "{r}{n}x"), ("X", 2, "{r}{n}X"), ("r", 2, "{n}r{c}"), ("J", 2, "{n}J"),
    ("gJ", 1, "{n}gJ"), ("~", 2, "{n}~"), ("g~", 1, "g~{m}"), ("gu", 1, "gu{m}"),
    ("gU", 1, "gU{m}"), (">>", 1, "{n}>>"), ("<<", 1, "{n}<<"),
    ("<C-a>", 1, "{n}<C-a>"),
    ("<C-x>", 1, "{n}<C-x>"),
    ("p", 3, "{r}{n}p"), ("P", 3, "{r}{n}P"),
    ("i", 3, "{n}i{i}<Esc>"), ("a", 3, "{n}a{i}<Esc>"), ("I", 2, "{n}I{i}<Esc>"),
    ("A", 2, "{n}A{i}<Esc>"), ("o", 2, "{n}o{i}<Esc>"), ("O", 2, "{n}O{i}<Esc>"),
    # INSERT の Ctrl-w / Ctrl-u / Ctrl-r（#1040）。Ctrl-r は無名レジスタを読む。
    ("i<C-w>", 1, "{n}i{i}<C-w>{i}<Esc>"), ("A<C-u>", 1, "{n}A{i}<C-u>{i}<Esc>"),
    ("a<C-r>", 1, '{n}a{i}<C-r>"{i}<Esc>'),
    (".", 3, "{n}."),
    ("/", 2, "/{p}<CR>"), ("?", 1, "?{p}<CR>"), ("n", 2, "{n}n"), ("N", 1, "{n}N"),
    ("*", 2, "{n}*"), ("#", 1, "{n}#"),
    ("m", 2, "m{k}"), ("'", 1, "'{k}"), ("`", 1, "`{k}"), ("''", 1, "''"), ("``", 1, "``"),
    ("v", 3, "v{w}{V}"), ("V", 2, "V{v}{V}"), ("<C-v>", 2, "<C-v>{v}{X}"),
    # 矩形の `I` `A` `c` `C` `>` `<`（#1042）。矩形の語の後だけに付く 1 行ずつ。
    ("<C-v>I", 1, "<C-v>{v}{n}I{i}<Esc>"), ("<C-v>A", 1, "<C-v>{v}{n}A{i}<Esc>"),
    ("<C-v>c", 1, "<C-v>{v}c{i}<Esc>"), ("<C-v>C", 1, "<C-v>{v}C{i}<Esc>"),
    ("<C-v>>", 1, "<C-v>{v}{n}>"), ("<C-v><", 1, "<C-v>{v}{n}<"),
    # 前の選択の種類は矩形もあり得るので、閉じる鍵は矩形の側（#1039）。
    ("gv", 1, "gv{X}"),
    ("gi", 1, "{n}gi{i}<Esc>"),
    ("<C-o>", 1, "{n}<C-o>"),
    ("<Tab>", 1, "{n}<Tab>"),
)
# 生成器 4 の語（Issue #1135）。INSERT の中の矢印・Home / End・<BS>。`--generator 3` は外す。
WORDS_4 = (
    ("i<Left>", 2, "i{i}<Left>{i}<Esc>"), ("a<Right>", 2, "a{i}<Right>{i}<Esc>"),
    ("A<Home>", 1, "A{i}<Home>{i}<Esc>"), ("i<End>", 1, "i{i}<End>{i}<Esc>"),
    ("i<BS>", 2, "i{i}<BS>{i}<Esc>"), ("0i<BS>", 1, "0i<BS>{i}<Esc>"),
    # `gI`（#1032）: 行の 1 桁目に挿入・回数は反復。
    ("gI", 1, "{n}gI{i}<Esc>"),
)
# この語の直後の `.` は重みを ARROW_DOT_FACTOR 倍にする（矢印の後の `.` と undo の単位を見る）。
# 生成器 5 の語（Issue #1224）。画面移動の語。`{q}` は z の回数（行の番号）、`{S}` は
# オペレータと VISUAL の中の H M L。`--generator 3` と `4` は外す（WORDS と WORDS_4 は変えない）。
WORDS_5 = (
    ("H", 4, "{n}H"), ("M", 3, "M"), ("L", 4, "{n}L"),
    ("zt", 3, "{q}zt"), ("zz", 3, "{q}zz"), ("zb", 3, "{q}zb"), ("z<CR>", 2, "{q}z<CR>"),
    ("z.", 2, "{q}z."), ("z-", 2, "{q}z-"), ("z+", 2, "{q}z+"), ("z^", 2, "{q}z^"),
    ("<C-d>", 4, "{n}<C-d>"), ("<C-u>", 4, "{n}<C-u>"), ("<C-f>", 3, "{n}<C-f>"),
    ("<C-b>", 3, "{n}<C-b>"), ("<PageUp>", 1, "<PageUp>"), ("<PageDown>", 1, "<PageDown>"),
    ("dS", 2, "{r}{n}d{S}"), ("yS", 2, "{r}{n}y{S}"), ("vS", 2, "v{S}{V}"),
)
# 生成器 6 の語（Issue #1353）。`{L}` は本文の終わりを越えうる回数（LONG_COUNTS）、`{G}` は回数つきの
# `{ } ( )`、`{R}` は必ず付くレジスタ（REGISTERS_6）、`{D}` は 2 桁の回数（`<Del>` が 1 桁を消す）、
# `{Z}` はその後の 1 命令。`--generator 3` `4` `5` は外す（WORDS〜WORDS_5 は変えない）。
# 重みは前の語の合計に対して約 3 割（新しい鍵を厚く引く）。
WORDS_6 = (
    ("<C-e>", 10, "{L}<C-e>"), ("<C-y>", 10, "{L}<C-y>"),
    ("{", 6, "{L}{"), ("}", 6, "{L}}"), ("(", 6, "{L}("), (")", 6, "{L})"),
    ("d{", 5, "{r}{n}d{G}"), ("y{", 5, "{r}{n}y{G}"), ("c{", 5, "{r}{n}c{G}{i}<Esc>"),
    ("v{", 5, "v{G}{V}"), ("V{", 3, "V{G}{V}"),
    ("<Del>", 5, "{r}{n}<Del>"), ("v<Del>", 3, "v{w}<Del>"), ("i<Del>", 5, "i{i}<Del>{i}<Esc>"),
    ("N<Del>", 5, "{D}<Del>{Z}"),
    ('"dd', 5, "{n}{R}{n}dd"), ('"yy', 5, "{n}{R}{n}yy"), ('"p', 5, "{R}{n}p"), ('"P', 3, "{R}{n}P"),
    ('".', 2, "{n}{R}{n}."),
)
PARAGRAPH_KEYS = ("{", "}", "(", ")")
# 回数の上限は 40（30〜60 行の本文の終わりを越える・#1341 の 200 より小さい）。
LONG_COUNTS = (5, 40)
# `"+` `"*` と数字（読みの依存がある）は入れない。
REGISTERS_6 = tuple('"' + name for name in "abcdefghijklmnopqrstuvwxyz") + (
    '"A', '"B', '"-', '"_', '""')
AFTER_DIGITS = ("x", "l", "j", "w", "dd", "yy", "p", "J", "<Del>")
# 生成器 6 の散文の本文（#1353）。文の終わりは Vim の `.` `!` `?` と閉じの `) ] " '`、全角は文の終わりでない。
PROSE_WORDS = ("alpha", "beta", "gamma", "word", "Hello", "foo_bar", "x1", "a.b", "e.g.", "(paren)",
               "[sq]", "{br}", '"dq"', "'sq'", "日本語", "かな", "漢字", "ＡＢＣ", "１２")
SENTENCE_ENDS = (".", ".", ".", "!", "?", ".)", '."', "!'", "?]", '.)"', "。", "。」", "！", "？",
                 "）。")
PROSE_SPACES = (" ", " ", " ", "  ", "\t")
# 段落の区切り: 空行 1 つ・2 つ・空白だけの行（区切りでない）・nroff のマクロの行（区切り）。
PARAGRAPH_BREAKS = (("",), ("",), ("",), ("",), ("", ""), ("  ",), (".PP",))
PROSE_FAMILY = 0.5
PROSE_OPEN = 0.25
# 生成器 5 の `{S}`（H M L）。
SCREEN_MOTIONS = ("{n}H", "M", "{n}L")
# 生成器 5 の本文と窓（#1224）。行は 2 桁の番号で始まり、本文の材料を 0〜4 個続ける。
NUMBERED_LINES = (30, 60)
NUMBERED_PIECES = 4
NUMBERED_EMPTY = 0.08
VISIBLE_LINES = (8, 12)
SCROLLOFFS = (0, 2, 3)
ARROW_WORDS = frozenset(("i<Left>", "a<Right>", "A<Home>", "i<End>", "i<BS>", "0i<BS>"))
ARROW_DOT_FACTOR = 16
# `g;` `g,` は語にしない。fuzz も 1 本の `:normal!` なので Vim では全体が 1 つの undo の単位
# （変更の列は 1 件）になり、命令ごとに単位を作る Nib といつも違う。契約 `--vim-marks` の
# verify_change_list が単位を分けた Vim の測定で守る（#1037・#1072 R5-2）。
# 鍵の型の中の {m}（オペレータの移動）。回数つきの移動と f/t の 1 文字を含む。
OPERATOR_MOTIONS = ("{n}h", "{n}l", "{n}j", "{n}k", "{n}w", "{n}b", "{n}e", "{n}W", "{n}B", "{n}E",
                    "{n}ge", "0", "^", "$", "g_", "gg", "G", "{n}f{c}", "{n}t{c}", "{n}F{c}",
                    "{n}T{c}", "%", "{n}-", "{n}+", "{n}<Space>", "{n}<BS>")
TEXT_OBJECTS = ("iw", "aw", "iW", "aW", 'i"', 'a"', "i'", "a'", "i(", "a(", "i{", "a{", "i[",
                "a[", "i<", "a<", "ib", "ab", "iB", "aB", "ip", "ap", "is", "as", "it", "at")
VISUAL_MOTIONS = ("{n}h", "{n}l", "{n}j", "{n}k", "{n}w", "{n}b", "{n}e", "{n}W", "{n}E", "0",
                  "^", "$", "{n}f{c}", "{n}t{c}", "G", "gg", "%", "o", "O")
# VISUAL を閉じる鍵。矩形の `> <` と `I A c C` は WORDS の別の行（#1042）なので外す。
VISUAL_ENDS = ("d", "x", "y", "r{c}", "~", "u", "U", ">", "<", "<Esc>")
BLOCK_ENDS = ("d", "x", "y", "r{c}", "~", "u", "U", "<Esc>")
REGISTERS = tuple('"' + name for name in "abcdefghijklmnopqrstuvwxyz") + (
    '"A', '"B', *('"' + digit for digit in "0123456789"), '"-', '"_', '""')
MARKS = ("a", "b", "c")
INSERT_PIECES = ("foo", "bar", "x", " ", "  ", "\t", "日本", "かな", "ＡＢ", ".", ",", "(", ")",
                 "<CR>", "z9")
# 生成器 4 の材料: 結合文字・異体字セレクタ・ZWJ の連なり・国旗（ADR 0053）。本文と挿入で共用。
UNICODE_PIECES = ("e\u0301", "か\u3099", "\u26a0\ufe0f",
                  "\U0001f468\u200d\U0001f469\u200d\U0001f467", "\U0001f1ef\U0001f1f5")
# 本文の材料（Issue #954 の 3）。`<b>…</b>` は `it` `at` のため、句点は `is` `as` のため。
TEXT_PIECES = ("alpha", "beta", "gamma", "foo_bar", "x1", "a.b", "word", "Hello", "end.",
               "(paren)", "[sq]", "{br}", "<w>", '"dq s"', "'sq'", "<b>tag</b>", ",", ";", "!",
               "?", ":", "-", "日本語", "かな", "漢字", "ＡＢＣ", "１２", "です。", "、")
# 生成器 4 で行末を全角にする割合と、その文字。
FULL_WIDTH_END = 0.15
FULL_WIDTH_ENDS = ("全", "角", "Ｚ")
# `{c}` が本文から取らない幅 0 のコードポイント（結合文字・異体字セレクタ・ZWJ）。
ZERO_WIDTH = frozenset("\u0301\u3099\ufe0f\u200d")
# 語の依存（Issue #963）。生成器の版は summary.md に書く（固定 seed の順が変わったら上げる）。
GENERATOR_VERSION = 4
GENERATORS = (3, 4, 5, 6)
# Vim に置く設定。Nib の `nrformats` は `bin,hex` の固定で、`-u NONE` の Vim の既定 `bin,octal,hex` の
# ままだと `07<C-a>` が 8 進で測られる（ADR 0015 の決定 14）。fixture へ写すときも同じ設定を書く。
ORACLE_SETTINGS = ["set nrformats=bin,hex"]
# --change: oracle に Vim の変更の印（&modified・changedtick・seq_cur）も測らせ、再生器に比べさせる
# （ADR 0181・#1440）。既定は測らない（前の走りの答えと比べる欄を変えない）。
CHANGE_MARKS = False
WORD_NAMES = tuple(kind for kind, _, _ in WORDS + WORDS_4 + WORDS_5 + WORDS_6)
# `H M L` も Vim の jump-motions（生成器 3 / 4 は作らないので、その列は変わらない）。オペレータと
# VISUAL の中の `H M L`（`dS` `yS` `vS`）も Vim の nv_scroll が setpcmark を呼ぶので跳び（#1233）。
# `{ } ( )` も jump-motions（Vim の nv_findpar と nv_brace が setpcmark を呼ぶ・オペレータつきも）。
JUMP_WORDS = frozenset(("G", "gg", "NG", "Ngg", "N%", "/", "?", "*", "#", "%", "n", "N", "'", "`",
                        "''", "``", "H", "M", "L", "dS", "yS", "vS",
                        "{", "}", "(", ")", "d{", "y{", "c{", "v{", "V{"))
# 生成器 5 までが引く跳びの集合。生成器 5 の固定 seed の列を変えないため、`dS` `yS` `vS` を跳びと
# 数えるのは依存の検査（shrink の候補）だけで、生成は前の集合で引く。生成器 6 は JUMP_WORDS で引く。
GENERATION_JUMP_WORDS = JUMP_WORDS - {"dS", "yS", "vS"}
SEARCH_WORDS = frozenset(("/", "?", "*", "#"))
NUMBERED_WRITERS = frozenset(("dd", "cc"))
NUMBERED_READS = tuple('"' + digit for digit in "123456789")
READERS = frozenset(("p", "P"))
OBJECT_CARRIERS = frozenset(("dobj", "cobj", "yobj", "v"))
CHARACTERS = ("a", "z", ".", "(", ")", "e", " ", "日", "x")
COUNT_LIMIT = 4
WORDS_LIMIT = 6
LINES_LIMIT = 12


def load_oracle():
    """eng/vim-oracle.py as a module (its file name has a hyphen)."""
    spec = importlib.util.spec_from_file_location("vim_oracle", ROOT / "eng" / "vim-oracle.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


ORACLE = load_oracle()
UNKNOWN_NAME = re.compile(r"<[A-Za-z][A-Za-z0-9-]*>")
# 鍵の名前の形をした文字列を文字として打つ fixture と、その文字列（#2492）。ここに無い `<名前>` は
# 書き誤りとして断る。fixture ごとに名指しし、余りも漏れも tests/conformance/test_vim_fuzz_fixtures.py
# が落とす。
LITERAL_NAMES = {
    "change-mark-macro-shl": "<j>",
    "insert-ctrl-g-big-u-closing-tag-keys-dot": "<div>",
    "insert-ctrl-g-big-u-closing-tag-keys-undo": "<div>",
}


def unknown_key_name(keys: str) -> str | None:
    """A `<name>` the key table does not hold (the replayer would skip the case)."""
    index = 0
    while index < len(keys):
        name = next((name for name in ORACLE.KEY_NAMES if keys.startswith(name, index)), None)
        if name is not None:
            index += len(name)
            continue
        match = UNKNOWN_NAME.match(keys, index)
        if match is not None:
            return match.group(0)
        index += 1
    return None


def text_pieces(generator: int) -> tuple[str, ...]:
    return TEXT_PIECES + (UNICODE_PIECES if generator >= 4 else ())


def insert_pieces(generator: int) -> tuple[str, ...]:
    return INSERT_PIECES + (UNICODE_PIECES if generator >= 4 else ())


def words_of(generator: int) -> tuple[tuple[str, int, str], ...]:
    return (WORDS + (WORDS_4 if generator >= 4 else ()) + (WORDS_5 if generator >= 5 else ())
            + (WORDS_6 if generator >= 6 else ()))


def generation_jumps(generator: int) -> frozenset[str]:
    """The jump words the generator counts: generator 6 counts `dS yS vS` too (#1233・#1353)."""
    return JUMP_WORDS if generator >= 6 else GENERATION_JUMP_WORDS


def prose_sentence(rng: random.Random) -> str:
    words = [rng.choice(PROSE_WORDS) for _ in range(rng.randint(1, 4))]
    return " ".join(words) + rng.choice(SENTENCE_ENDS)


def prose_line(rng: random.Random) -> str:
    """One to three sentences; a quarter of the lines go on into the next line (no end)."""
    parts = [prose_sentence(rng) for _ in range(rng.randint(1, 3))]
    line = "".join(part + rng.choice(PROSE_SPACES) for part in parts[:-1]) + parts[-1]
    if rng.random() < PROSE_OPEN:
        line += " " + " ".join(rng.choice(PROSE_WORDS) for _ in range(rng.randint(1, 2)))
    return line


def generate_prose_text(rng: random.Random) -> str:
    """Generator 6's prose buffer (#1353): 30 to 60 lines of paragraphs of one to five lines."""
    target = rng.randint(*NUMBERED_LINES)
    lines: list[str] = []
    while len(lines) < target:
        if lines:
            lines.extend(rng.choice(PARAGRAPH_BREAKS))
        lines.extend(prose_line(rng) for _ in range(rng.randint(1, 5)))
    lines = lines[:target]
    while lines and not lines[-1].strip():
        lines.pop()
    return "\n".join(lines)


def generate_numbered_text(rng: random.Random) -> str:
    """Generator 5's buffer: 30 to 60 short lines, each a two-digit number and a few pieces."""
    lines = []
    count = rng.randint(*NUMBERED_LINES)
    for number in range(1, count + 1):
        if 1 < number < count and rng.random() < NUMBERED_EMPTY:
            lines.append("")
            continue
        pieces = [rng.choice(TEXT_PIECES) for _ in range(rng.randint(0, NUMBERED_PIECES))]
        lines.append(" ".join([f"{number:02d}", *pieces]))
    return "\n".join(lines)


def generate_window(rng: random.Random, text: str) -> dict:
    """Generator 5's window: `set scrolloff=` and a viewport whose start sits inside the margin.

    The oracle's probe refuses a window Vim would move on its own (the start outside the margin), so
    the start line keeps `min(scrolloff, (visible_lines - 1) // 2)` lines above and below it, except
    at the buffer's ends, and the start column is the first byte of a character of that line.
    """
    lines = text.split("\n")
    scrolloff = rng.choice(SCROLLOFFS)
    visible = rng.randint(*VISIBLE_LINES)
    first = rng.randint(1, max(1, len(lines) - visible + 1))
    margin = min(scrolloff, (visible - 1) // 2)
    last = min(len(lines), first + visible - 1)
    low = 1 if first == 1 else first + margin
    high = len(lines) if last == len(lines) else last - margin
    line = rng.randint(low, max(low, high))
    content = lines[line - 1]
    starts = [len(content[:index].encode("utf-8")) + 1 for index in range(len(content))]
    column = rng.choice(starts) if starts and rng.random() < 0.5 else 1
    return {"settings": [*ORACLE_SETTINGS, f"set scrolloff={scrolloff}"], "scrolloff": scrolloff,
            "viewport": {"visible_lines": visible, "first_visible": first, "line": line,
                         "column": column}}


def generate_text(rng: random.Random, generator: int = GENERATOR_VERSION) -> str:
    if generator >= 6 and rng.random() < PROSE_FAMILY:
        return generate_prose_text(rng)
    if generator >= 5:
        return generate_numbered_text(rng)
    table = text_pieces(generator)
    lines = []
    for _ in range(rng.randint(1, LINES_LIMIT)):
        if rng.random() < 0.12:
            lines.append("")
            continue
        indent = rng.choice(("", "", "", "  ", "\t", "    "))
        pieces = [rng.choice(table) for _ in range(rng.randint(1, 6))]
        separators = [rng.choice((" ", " ", " ", "  ", "\t", "")) for _ in pieces]
        line = indent + "".join(piece + separator for piece, separator in zip(pieces, separators))
        line = line.rstrip(" \t") + rng.choice(("", "", "", " ", "  "))
        # 生成器 4 だけ: 行末の全角（乱数の消費は生成器 3 の後ろに足す）。
        if generator >= 4 and rng.random() < FULL_WIDTH_END:
            line = line.rstrip(" \t") + rng.choice(FULL_WIDTH_ENDS)
        lines.append(line)
    while lines and lines[-1] == "":
        lines.pop()
    return "\n".join(lines) if lines else "alpha"


def patterns_of(text: str) -> list[str]:
    """Literal search patterns: ASCII words and Japanese runs that are in the buffer."""
    return sorted(set(re.findall(r"[A-Za-z0-9]+|[\u3040-\u30ff\u4e00-\u9fff]+", text)))


def expand_word(rng: random.Random, template: str, text: str, marks: tuple[str, ...] = MARKS,
                registers: tuple[str, ...] = REGISTERS, generator: int = GENERATOR_VERSION) -> str:
    def count() -> str:
        return "" if rng.random() < 0.6 else str(rng.randint(1, COUNT_LIMIT))

    def character() -> str:
        # 幅 0 のコードポイントは生成器 3 の本文に無いので、外しても生成器 3 の消費は同じ。
        own = [c for c in text if c not in "\n<\\" and c not in ZERO_WIDTH]
        return rng.choice(own) if own and rng.random() < 0.7 else rng.choice(CHARACTERS)

    def insert() -> str:
        table = insert_pieces(generator)
        return "".join(rng.choice(table) for _ in range(rng.randint(0, 3)))

    def long_count() -> str:
        # 生成器 6 だけの回数（#1353）: 半分は無し・多くは 1〜4・ときどき本文の終わりを越える。
        draw = rng.random()
        if draw < 0.5:
            return ""
        return str(rng.randint(1, COUNT_LIMIT) if draw < 0.85 else rng.randint(*LONG_COUNTS))

    def pattern() -> str:
        found = patterns_of(text)
        if not found:
            return "zz"
        word = rng.choice(found)
        start = rng.randint(0, max(0, len(word) - 1))
        return word[start:start + rng.randint(1, len(word) - start)]

    fill = {
        "{n}": count, "{N}": lambda: str(rng.randint(1, LINES_LIMIT)),
        "{P}": lambda: str(rng.randint(1, 100)), "{B}": lambda: str(rng.randint(1, 20)),
        "{c}": character, "{i}": insert, "{p}": pattern, "{k}": lambda: rng.choice(marks),
        "{r}": lambda: "" if rng.random() < 0.7 else rng.choice(registers),
        "{m}": lambda: expand_word(rng, rng.choice(OPERATOR_MOTIONS), text, generator=generator),
        "{o}": lambda: rng.choice(TEXT_OBJECTS),
        "{v}": lambda: "".join(expand_word(rng, rng.choice(VISUAL_MOTIONS), text,
                                           generator=generator)
                               for _ in range(rng.randint(1, 3))),
        "{w}": lambda: "".join(expand_word(rng, rng.choice(VISUAL_MOTIONS), text,
                                           generator=generator)
                               if rng.random() < 0.7 else rng.choice(TEXT_OBJECTS)
                               for _ in range(rng.randint(1, 3))),
        "{V}": lambda: expand_word(rng, rng.choice(VISUAL_ENDS), text, generator=generator),
        "{X}": lambda: expand_word(rng, rng.choice(BLOCK_ENDS), text, generator=generator),
        # 生成器 5 だけの枠（#1224）。z の回数は本文の行の番号、{S} は H M L。
        "{q}": lambda: "" if rng.random() < 0.6 else str(rng.randint(1, text.count("\n") + 1)),
        "{S}": lambda: expand_word(rng, rng.choice(SCREEN_MOTIONS), text, generator=generator),
        # 生成器 6 だけの枠（#1353）。
        "{L}": long_count, "{G}": lambda: long_count() + rng.choice(PARAGRAPH_KEYS),
        "{R}": lambda: rng.choice(REGISTERS_6), "{D}": lambda: str(rng.randint(10, 99)),
        "{Z}": lambda: rng.choice(AFTER_DIGITS),
    }
    result = []
    index = 0
    while index < len(template):
        slot = template[index:index + 3]
        if slot in fill:
            result.append(fill[slot]())
            index += 3
        else:
            result.append(template[index])
            index += 1
    return "".join(result)


def initial_state() -> dict:
    """What the words so far did: jumped, searched, wrote "1 (unnamed dd/cc), set which marks,
    and the last word's kind (the `.` weight after an INSERT arrow word reads it)."""
    return {"jumped": False, "searched": False, "numbered": False, "marks": frozenset(),
            "last": ""}


def available(kind: str, state: dict) -> bool:
    """Whether the state allows the word kind at all (Issue #963)."""
    # `Ctrl-o` `Ctrl-i` も跳びの後だけ（-es の Vim は開いた最終行をジャンプの列に持つ・#1037）。
    if kind in ("''", "``", "<C-o>", "<Tab>"):
        return state["jumped"]
    if kind in ("n", "N"):
        return state["searched"]
    if kind in ("'", "`"):
        return bool(state["marks"])
    return True


def word_holds(state: dict, kind: str, keys: str) -> bool:
    """Whether a generated word's dependencies hold in the state (the shrinker re-checks them)."""
    if not available(kind, state):
        return False
    if kind in ("'", "`") and keys[1:2] not in state["marks"]:
        return False
    return not (kind in READERS and keys.startswith(NUMBERED_READS) and not state["numbered"])


def advanced(state: dict, kind: str, keys: str, jumps: frozenset[str] = JUMP_WORDS) -> dict:
    """The state after a word. `jumps` is GENERATION_JUMP_WORDS while generating (#1233)."""
    return {"jumped": state["jumped"] or kind in jumps,
            "searched": state["searched"] or kind in SEARCH_WORDS,
            "numbered": state["numbered"] or (kind in NUMBERED_WRITERS and not keys.startswith('"')),
            "marks": state["marks"] | ({keys[1]} if kind == "m" else set()),
            "last": kind}


def dependencies_hold(words: list[tuple[str, str]]) -> bool:
    state = initial_state()
    for kind, keys in words:
        if not word_holds(state, kind, keys):
            return False
        state = advanced(state, kind, keys)
    return True


def weight_of(kind: str, weight: int, state: dict) -> int:
    """`.` right after an INSERT arrow word weighs ARROW_DOT_FACTOR times (generator 4 only)."""
    return weight * ARROW_DOT_FACTOR if kind == "." and state["last"] in ARROW_WORDS else weight


def generate_case(rng: random.Random, excluded: frozenset[str],
                  generator: int = GENERATOR_VERSION) -> tuple[str, list[tuple[str, str]]]:
    """A buffer and its words, each word a (kind, keys) pair the words before it allow."""
    text = generate_text(rng, generator)
    pool = [word for word in words_of(generator) if word[0] not in excluded]
    unnumbered = tuple(name for name in REGISTERS if name not in NUMBERED_READS)
    words: list[tuple[str, str]] = []
    state = initial_state()
    target = rng.randint(1, WORDS_LIMIT)
    attempts = 0
    while len(words) < target and attempts < 50:
        attempts += 1
        choices = [word for word in pool if available(word[0], state)]
        if not choices:
            break
        kind, _, template = rng.choices(
            choices, [weight_of(name, weight, state) for name, weight, _ in choices])[0]
        marks = tuple(sorted(state["marks"])) if kind in ("'", "`") else MARKS
        registers = unnumbered if kind in READERS and not state["numbered"] else REGISTERS
        keys = expand_word(rng, template, text, marks, registers, generator)
        joined = "".join(keys for _, keys in words) + keys
        if unknown_key_name(joined) is None:
            words.append((kind, keys))
            state = advanced(state, kind, keys, generation_jumps(generator))
    return text, words


def escape(value: str) -> str:
    return (value.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t")
            .replace("\r", "\\r"))


def unescape(value: str) -> str:
    out = []
    index = 0
    while index < len(value):
        character = value[index]
        if character == "\\" and index + 1 < len(value):
            index += 1
            out.append({"n": "\n", "t": "\t", "r": "\r"}.get(value[index], value[index]))
        else:
            out.append(character)
        index += 1
    return "".join(out)


def escaped_keys(name: str, keys: str) -> str:
    """The keys field: `\\<div>` where the fixture types `<div>` as text, so the replayer reads the
    same characters and refuses only the names nobody declared (#2492)."""
    literal = LITERAL_NAMES.get(name)
    return escape(keys) if literal is None else escape(keys).replace(literal, "\\" + literal)


def replay_line(measured: dict) -> str:
    values = (measured["name"], measured["text"], measured["keys"], measured["expected"],
              str(measured["line"]), str(measured["column"]), measured["register"],
              measured["register_kind"])
    viewport = measured.get("viewport")
    if viewport is not None:
        # viewport つきの件は 6 欄を足す（tests/unit/VimReplayMain.cpp の冒頭・#1224）。
        values += tuple(str(viewport[key]) for key in (
            "visible_lines", "first_visible", "line", "column", "expected_first_visible",
            "expected_scroll_lines"))
    settings = measured.get("settings", [])
    if settings:
        # 再生が鍵の前に流す設定の行（oracle の replayed_settings・余白の `set scrolloff=N` も
        # ここ・#1626）。改行でつなぐ。
        values += ("settings=" + "\n".join(settings),)
    change = measured.get("change")
    if change is not None:
        # 変更の印は最後の 1 欄（--change・ADR 0181・#1440）。
        values += ("change=" + "".join("1" if change[key] else "0"
                                       for key in ("modified", "changed", "undo")),)
    fields = [escape(value) for value in values]
    fields[2] = escaped_keys(measured["name"], measured["keys"])
    return "\t".join(fields)


def replay(replayer: Path, work: Path, measured: list[dict]) -> dict[str, dict]:
    """name -> {"status": ok|mismatch|skip, "fields": {field: (expected, actual)}, "reason"}."""
    source = work / "replay-input.tsv"
    source.write_bytes(("".join(replay_line(m) + "\n" for m in measured)).encode("utf-8"))
    finished = subprocess.run([str(replayer), "--fixtures", str(source)], capture_output=True,
                              check=False)
    if finished.returncode != 0:
        raise RuntimeError(f"nib_vim_replay failed ({finished.returncode}): "
                           f"{finished.stderr.decode('utf-8', errors='replace')[-2000:]}")
    results: dict[str, dict] = {}
    for line in finished.stdout.decode("utf-8").split("\n"):
        if not line:
            continue
        status, _, rest = line.partition(" ")
        name, _, detail = rest.partition(" ")
        entry = results.setdefault(name, {"status": status, "fields": {}, "reason": ""})
        if status == "mismatch":
            entry["status"] = "mismatch"
            match = re.fullmatch(r"(\S+) expected=(.*) actual=(.*)", detail)
            if match is None:
                raise RuntimeError(f"unreadable replayer line: {line!r}")
            entry["fields"][match.group(1)] = (unescape(match.group(2)), unescape(match.group(3)))
        elif status == "skip":
            entry["reason"] = detail
    missing = [m["name"] for m in measured if m["name"] not in results]
    if missing:
        raise RuntimeError(f"nib_vim_replay wrote nothing for {missing[:5]}")
    return results


def measure(work: Path, name: str, text: str, keys: str,
            window: dict | None = None) -> tuple[dict | None, str]:
    """The oracle's answer, or None and the reason it refused. `window` is generator 5's
    settings and viewport (`generate_window`); the answer then carries the settings the replayer
    types before the keys (`replayed_settings`, #1626)."""
    fixture = {"name": name, "text": text, "keys": keys, "settings": ORACLE_SETTINGS}
    if CHANGE_MARKS:
        fixture["change"] = True
    if window is not None:
        fixture.update(settings=window["settings"], viewport=window["viewport"])
    try:
        answer = ORACLE.measure(work, fixture)
        # 再生へは oracle と同じ設定の行を渡す（Nib の固定値と同じ nrformats は外れる・#1626）。
        answer["settings"] = ORACLE.replayed_settings(fixture["settings"])
        return answer, ""
    except ValueError as error:
        return None, f"ValueError: {error}"
    except RuntimeError as error:
        return None, f"RuntimeError: {str(error).splitlines()[0] if str(error) else ''}"


def still_differs(replayer: Path, work: Path, text: str, keys: str, fields: set[str],
                  window: dict | None = None) -> dict | None:
    if not keys:
        return None
    measured, _ = measure(work, "shrink", text, keys, window)
    if measured is None:
        return None
    result = replay(replayer, work, [measured])["shrink"]
    if result["status"] == "mismatch" and fields & set(result["fields"]):
        return {"measured": measured, "result": result}
    return None


def shrink(replayer: Path, work: Path, text: str, words: list[tuple[str, str]],
           fields: set[str], window: dict | None = None) -> dict:
    """Deletes words, then lines, while Vim and Nib still disagree on one of the same fields.
    With a window (generator 5) it deletes only words: a deleted line would move the window."""
    current = list(words)
    lines = text.split("\n")
    last = None
    changed = True
    while changed:
        changed = False
        for index in reversed(range(len(current))):
            if len(current) == 1:
                break
            candidate = current[:index] + current[index + 1:]
            if not dependencies_hold(candidate):
                continue
            found = still_differs(replayer, work, "\n".join(lines),
                                  "".join(k for _, k in candidate), fields, window)
            if found is not None:
                current, last, changed = candidate, found, True
        for index in reversed(range(len(lines))):
            if len(lines) == 1 or window is not None:
                break
            candidate = lines[:index] + lines[index + 1:]
            joined = "\n".join(candidate)
            if joined.endswith("\n") or not joined:
                continue
            found = still_differs(replayer, work, joined, "".join(k for _, k in current), fields)
            if found is not None:
                lines, last, changed = candidate, found, True
    keys = "".join(k for _, k in current)
    if last is None:
        last = still_differs(replayer, work, "\n".join(lines), keys, fields, window)
    minimal = {"name": "", "text": "\n".join(lines), "keys": keys,
               **window_fields(window),
               "words": [kind for kind, _ in current], "word_keys": [k for _, k in current]}
    if last is not None:
        minimal["oracle"] = oracle_values(last["measured"])
        minimal["nib"] = {field: actual for field, (_, actual) in last["result"]["fields"].items()}
    return minimal


def oracle_values(measured: dict) -> dict:
    values = {"text": measured["expected"], "line": measured["line"], "column": measured["column"],
              "register": measured["register"], "register_kind": measured["register_kind"]}
    viewport = measured.get("viewport")
    if viewport is not None:
        values.update(first_visible=viewport["expected_first_visible"],
                      scroll=viewport["expected_scroll_lines"])
    change = measured.get("change")
    if change is not None:
        # 再生器が書く欄の値と同じ 0 / 1（--change・ADR 0181）。
        values.update({key: "1" if change[key] else "0" for key in ("modified", "changed", "undo")})
    return values


def window_fields(window: dict | None) -> dict:
    """The fixture keys of a generator 5 window (`settings` and `viewport`), so a mismatch's
    `name` / `text` / `keys` / `settings` / `viewport` copy into tests/vim/fixtures.json as they are."""
    if window is None:
        return {}
    return {"settings": window["settings"], "viewport": window["viewport"]}


def covered_by(kinds: list[str], representative: list[str]) -> bool:
    """Whether a representative's minimal words appear in order among a case's words."""
    position = 0
    for kind in kinds:
        if position < len(representative) and kind == representative[position]:
            position += 1
    return position == len(representative)


def vim_errors(work: Path, text: str, keys: str, window: dict | None = None) -> str:
    """Vim's error lines for a refused case: the oracle's probe again under `-V1` (Issue #963).

    The oracle's `-es` run writes nothing to stderr, so this second run (same probe, same buffer)
    exists only to show which E-number refused; it never feeds a measurement. A generator 5 case
    runs the viewport probe the oracle ran (`--not-a-term` in place of `-es`).
    """
    diagnose = work / "diagnose"
    diagnose.mkdir(parents=True, exist_ok=True)
    (diagnose / "input.txt").write_bytes(text.encode("utf-8"))
    settings, viewport = ([], None) if window is None else (window["settings"], window["viewport"])
    (diagnose / "probe.vim").write_text(ORACLE.probe_script(settings, keys, viewport),
                                        encoding="utf-8")
    mode = "-es" if window is None else "--not-a-term"
    command = [str(ORACLE.VIM), "-u", "NONE", "-i", "NONE", "-N", "-n", mode, "-V1",
               "--cmd", "lang mes C", "-S", "probe.vim", "input.txt"]
    try:
        finished = subprocess.run(command, cwd=diagnose, capture_output=True,
                                  timeout=ORACLE.ORACLE_TIMEOUT_SECONDS)
    except subprocess.TimeoutExpired:
        return "timed out"
    lines = finished.stderr.decode("utf-8", errors="replace").splitlines()
    return "\n".join(line.strip() for line in lines if re.match(r"\s*E\d+:", line))


def rejecting_word(work: Path, text: str, words: list[tuple[str, str]],
                   window: dict | None = None) -> str:
    """The word whose prefix first makes the oracle refuse (the last word when only all of it does)."""
    for size in range(1, len(words)):
        answer, _ = measure(work, "diagnose", text, "".join(k for _, k in words[:size]), window)
        if answer is None:
            return words[size - 1][0]
    return words[-1][0] if words else "?"


def object_name(name: str) -> bool:
    return name in TEXT_OBJECTS and name not in WORD_NAMES


def known_issue(words: list[tuple[str, str]], known: list[tuple[str, tuple[str, ...]]]) -> str | None:
    """The first `--known` Issue one of whose names the words hold, or None for a new difference."""
    for issue, names in known:
        for name in names:
            if object_name(name):
                hit = any(kind in OBJECT_CARRIERS and name in keys for kind, keys in words)
            else:
                hit = any(kind == name for kind, _ in words)
            if hit:
                return issue
    return None


def scrolled_then_one_key(judged: dict) -> bool:
    """#1310: Vim keeps the window `<C-e>` / `<C-y>` set until the caret's line or the text changes;
    with `scrolloff` above 0 the next key may set `first_visible` differently. Only a shrunk case
    whose words are exactly the scroll and one word after it, differing on `first_visible`: an
    unshrunk case or three words left may hide another cause (#1365 review)."""
    words, window = judged["words"], judged["window"]
    return (judged["shrunk"] and window is not None and window["scrolloff"] > 0
            and len(words) == 2 and words[0][0] in ("<C-e>", "<C-y>")
            and "first_visible" in judged["fields"])


BOTTOM_ALIGN = re.compile(r"^(\d*)z[b-]$")
STALE_BOTTOM_READERS = ("<C-b>", "<C-y>", "<C-f>", "L", "M")


def stale_bottom_after_zb(judged: dict) -> bool:
    """#1483: `zb` / `z-` (`scroll_cursor_bot(0, TRUE)`) set `w_botline` to the caret's line + 1 and
    keep it when the top lands on line 1 short of a full window; the oracle's single `:normal!` never
    redraws, so the next `<C-b>` `<C-y>` `<C-f>` `L` `M` reads the old bottom (an interactive Vim,
    which redraws between keys, agrees with Nib · ADR 0146). Only a shrunk case of exactly that word
    and one reader, differing on the window and caret only, from a window whose top is not already 1
    (else `zb` restores the bottom), where Vim 9.1 measured the old bottom (PR #1504 review):
    - the `zb` has no count or a count equal to the caret's line (`5zb` from another line moves the
      caret first and leaves no old bottom);
    - the line plus `scrolloff` (capped at `(height - 1) / 2`) fits the window and the line sits
      above its last row (else the top does not land on 1 short of full);
    - `<C-b>` `<C-y>` only with `scrolloff` above 0 (`cursor_correct` wants no row below at 0);
    - `M` only with the line at least two above the last row (one above may round to the same row).
    `j` `k` `l` between them refresh the bottom in Vim, so a case with any third word is not known."""
    words, window = judged["words"], judged["window"]
    if not (judged["shrunk"] and window is not None and len(words) == 2):
        return False
    (align_kind, align_keys), (reader, _) = words
    match = BOTTOM_ALIGN.match(align_keys)
    if align_kind not in ("zb", "z-") or match is None or reader not in STALE_BOTTOM_READERS:
        return False
    viewport, scrolloff = window["viewport"], window["scrolloff"]
    line, height = viewport["line"], viewport["visible_lines"]
    if match.group(1) and int(match.group(1)) != line:
        return False
    margin = min(scrolloff, (height - 1) // 2)
    if reader in ("<C-b>", "<C-y>") and scrolloff == 0:
        return False
    if reader == "M" and line > height - 2:
        return False
    return (viewport["first_visible"] != 1 and line < height and line + margin <= height
            and judged["fields"] <= {"line", "column", "first_visible"})


SCROLL_DOWN = re.compile(r"^(\d+)<C-e>$")
TOP_LINE = re.compile(r"^[1-3]?H$")


def stale_bottom_before_h(judged: dict) -> bool:
    """#1374: after a counted `<C-e>` the oracle's single `:normal!` has not redrawn, so `VALID_BOTLINE`
    is off and `H`'s `cursor_correct` -> `validate_botline` -> `comp_botline` -> `check_cursor_moved`
    sees the top line it placed the caret on and drops `VALID_TOPLINE`; with `:redraw!` between the
    keys Vim keeps the top that `<C-e>` set, as Nib does (ADR 0019 the #1374 addendum 4 · PR #1543
    review V-1543 M2). Only what Vim 9.1 measured (60 lines, windows 8/10/12 rows high): a shrunk case
    of exactly a `<C-e>` with a count of 2 or more and an `H` with no count or 1 to 3, differing on
    `first_visible` only, with `scrolloff` above 0 and at least half the height (`2 * so >= height`;
    `so=4` in 10 rows, `so=3` in 8 rows and `so=4` in 12 rows did not differ) and the text's end
    above the window's last row after the scroll (windows in the middle of the text did not differ).
    A plain `<C-e>`, `zt` `z<CR>` `z.` before `H`, and `M` `L` after it are not known."""
    words, window = judged["words"], judged["window"]
    if not (judged["shrunk"] and window is not None and len(words) == 2):
        return False
    (scroll_kind, scroll_keys), (top_kind, top_keys) = words
    scrolled = SCROLL_DOWN.match(scroll_keys)
    if scroll_kind != "<C-e>" or scrolled is None or top_kind != "H" or not TOP_LINE.match(top_keys):
        return False
    count, viewport, scrolloff = int(scrolled.group(1)), window["viewport"], window["scrolloff"]
    height, lines = viewport["visible_lines"], judged.get("lines")
    return (count >= 2 and scrolloff > 0 and 2 * scrolloff >= height and lines is not None
            and viewport["first_visible"] + count + height - 1 > lines
            and judged["fields"] == {"first_visible"})


SEARCH_OPERATOR = re.compile(r'^(?:".)?\d*[dcy]\d*[nN*#/?]')
# 生成器 6 の既定の既知（#1353）。1 行が Issue・説明・判定の述語（`judged_case` の辞書を読む）。
# 名前の `--known` の後に読む。閉じた Issue と直した Issue の行は置かない（直った後に別の原因を
# 隠す・#1365 のレビュー: #1231 は閉じ、#1337 は PR #1355 で直した）。
# #1341（巨大な回数の `@` `p`）は生成しない（回数は LONG_COUNTS の 40 まで）ので行は無い。
# #1483 は閉じるが直さない違い（oracle の 1 本の `:normal!` だけの形・Nib は対話の Vim と同じ・
# ADR 0146 の #1483 の追補）なので、閉じた後も行を残す。述語は最小の 2 語に狭めてある。
DEFAULT_KNOWN = (
    # #1374 は直さない違い（oracle の 1 本の `:normal!` だけの形・Nib は対話の Vim と同じ・
    # ADR 0019 の #1374 の追補 4）。#1310 の述語も同じ形を拾うので、狭いこちらを先に読む。
    ("1374", "回数つきの `<C-e>` の後の `H` が先頭を決め直す（`:normal!` の中だけの違い）",
     stale_bottom_before_h),
    ("1310", "so>0 の `<C-e>` `<C-y>` と後の 1 語だけに縮んだ `first_visible` の違い",
     scrolled_then_one_key),
    ("1344", "検索つきのオペレータ",
     lambda judged: any(SEARCH_OPERATOR.match(keys) for _, keys in judged["words"])),
    ("1483", "先頭が 1 行目に詰まった `zb` `z-` と古い下端を読む 1 語（`:normal!` の中だけの違い）",
     stale_bottom_after_zb),
)


def default_known(judged: dict, rules: tuple = DEFAULT_KNOWN) -> str | None:
    """The first DEFAULT_KNOWN Issue whose rule the judged case matches."""
    return next((issue for issue, _, rule in rules if rule(judged)), None)


def shrunk_of(entry: dict, mismatches: list[dict]) -> dict | None:
    """The minimal case the known check reads: the entry's own, or its representative's."""
    if "minimal" in entry:
        return entry["minimal"]
    if "represented_by" in entry:
        representative = next(e for e in mismatches if e["name"] == entry["represented_by"])
        return shrunk_of(representative, mismatches)
    return None


def judged_case(entry: dict, by_name: dict, mismatches: list[dict]) -> dict:
    """What the known checks read: the minimal words and their differing fields when shrunk,
    otherwise all the words and fields, with the case's window."""
    minimal = shrunk_of(entry, mismatches)
    if minimal is not None:
        words = list(zip(minimal["words"], minimal["word_keys"]))
        fields = set(minimal.get("nib", {})) or set(entry["fields"])
    else:
        words, fields = list(by_name[entry["name"]]["words"]), set(entry["fields"])
    case = by_name[entry["name"]]
    return {"words": words, "fields": fields, "shrunk": minimal is not None,
            "window": case["window"], "lines": case["text"].count("\n") + 1}


def fuzz(args: argparse.Namespace, seed: int, out: Path) -> dict:
    work = out / "work"
    work.mkdir(parents=True, exist_ok=True)
    rng = random.Random(seed)
    excluded = frozenset(args.exclude)
    cases = []
    for number in range(1, args.count + 1):
        text, words = generate_case(rng, excluded, args.generator)
        # 窓は生成器 5 だけが引く（生成器 3 / 4 の乱数の消費は変えない・#1224）。
        window = generate_window(rng, text) if args.generator >= 5 else None
        cases.append({"name": f"fuzz-{seed}-{number:04d}", "text": text, "words": words,
                      "window": window})
    (out / "cases.json").write_text(
        json.dumps([{"name": case["name"], "text": case["text"],
                     "keys": "".join(k for _, k in case["words"]),
                     **window_fields(case["window"]),
                     "words": [kind for kind, _ in case["words"]]} for case in cases],
                   ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")
    measured, rejected = [], []
    for case in cases:
        keys = "".join(k for _, k in case["words"])
        window = case["window"]
        answer, reason = measure(work, case["name"], case["text"], keys, window)
        if answer is None:
            rejected.append({"name": case["name"], "text": case["text"], "keys": keys,
                             **window_fields(window),
                             "words": [kind for kind, _ in case["words"]],
                             "word": rejecting_word(work, case["text"], case["words"], window),
                             "reason": reason,
                             "stderr": vim_errors(work, case["text"], keys, window)})
        else:
            measured.append(answer)
    results = replay(args.replay, work, measured) if measured else {}
    by_name = {case["name"]: case for case in cases}
    mismatches, skipped, matched = [], [], 0
    for answer in measured:
        result = results[answer["name"]]
        if result["status"] == "ok":
            matched += 1
            continue
        if result["status"] == "skip":
            skipped.append({"name": answer["name"], "reason": result["reason"]})
            continue
        case = by_name[answer["name"]]
        mismatches.append({
            "name": answer["name"], "text": answer["text"], "keys": answer["keys"],
            **window_fields(case["window"]),
            "words": [kind for kind, _ in case["words"]],
            "fields": sorted(result["fields"]), "oracle": oracle_values(answer),
            "nib": {field: actual for field, (_, actual) in result["fields"].items()},
        })
    if args.shrink:
        representatives: list[dict] = []
        for entry in mismatches:
            grouped = len(mismatches) >= 50 and next(
                (rep for rep in representatives
                 if set(rep["fields"]) & set(entry["fields"])
                 and covered_by(entry["words"], rep["minimal"]["words"])), None)
            if grouped:
                entry["represented_by"] = grouped["name"]
                continue
            case = by_name[entry["name"]]
            entry["minimal"] = shrink(args.replay, work, case["text"], case["words"],
                                      set(entry["fields"]), case["window"])
            entry["minimal"]["name"] = entry["name"] + "-min"
            representatives.append(entry)
    rules = DEFAULT_KNOWN if args.generator >= 6 and not args.no_known_defaults else ()
    for entry in mismatches:
        judged = judged_case(entry, by_name, mismatches)
        entry["known"] = (known_issue(judged["words"], args.known)
                          or default_known(judged, rules))
    (out / "mismatches.json").write_text(
        json.dumps(mismatches, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")
    (out / "rejected.json").write_text(
        json.dumps(rejected, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")
    tally = {"seed": seed, "generated": len(cases), "rejected": len(rejected),
             "skipped": len(skipped), "matched": matched, "mismatched": len(mismatches),
             "known": sum(1 for e in mismatches if e["known"] is not None),
             "new": sum(1 for e in mismatches if e["known"] is None)}
    summary = summary_text(args, tally, rejected, skipped, mismatches)
    (out / "summary.md").write_text(summary, encoding="utf-8", newline="\n")
    print(f"seed {seed}: generated {len(cases)}  rejected {len(rejected)}  skipped {len(skipped)}  "
          f"matched {matched}  mismatched {len(mismatches)} (known {tally['known']}  "
          f"new {tally['new']})  -> {out / 'summary.md'}")
    return {"tally": tally, "mismatches": mismatches}


def fenced(value: str) -> str:
    return "`` " + value.replace("\n", "⏎").replace("\t", "→") + " ``"


def settings_lines(args: argparse.Namespace) -> list[str]:
    known = "; ".join(f"#{issue}: {' '.join(fenced(name) for name in names)}"
                      for issue, names in args.known)
    defaults = ("; ".join(f"#{issue}: {text}" for issue, text, _ in DEFAULT_KNOWN)
                if args.generator >= 6 and not args.no_known_defaults else "なし")
    return [f"- generator={args.generator}（語の依存・Issue #963・INSERT の中の鍵と結合文字は 4・"
            "viewport と画面移動の語は 5・`<C-e>` `<C-y>` `{ } ( )` `<Del>` とレジスタの回数は 6）",
            f"- Vim: {ORACLE.vim_version()}", f"- replayer: `{args.replay}`",
            f"- shrink: {'on' if args.shrink else 'off'}",
            "- exclude: " + (" ".join(fenced(name) for name in args.exclude) or "なし"),
            "- known: " + (known or "なし"), "- known（既定・生成器 6）: " + defaults, ""]


def word_groups(entries: list[dict]) -> list[list[dict]]:
    """Differences folded by their word sequence (the minimal one when shrunk), in the order each
    sequence first appears (#1233: nine `{N}z^` alone were listed one by one)."""
    groups: dict[tuple[str, ...], list[dict]] = {}
    for entry in entries:
        words = entry["minimal"]["words"] if "minimal" in entry else entry["words"]
        groups.setdefault(tuple(words), []).append(entry)
    return list(groups.values())


def group_lines(groups: list[list[dict]]) -> list[str]:
    """`summary.md`'s kinds: one line per word sequence, with its count and names."""
    lines = ["## 新規の不一致の種類（同じ語の列で畳む・最小化した件はその語）", ""]
    for group in sorted(groups, key=len, reverse=True):
        first = group[0]
        words = first["minimal"]["words"] if "minimal" in first else first["words"]
        lines.append(f"- {fenced(' '.join(words))}: {len(group)}"
                     f"（{' '.join(entry['name'] for entry in group)}）")
    if not groups:
        lines.append("- 0")
    lines.append("")
    return lines


def mismatch_lines(entry: dict, mismatches: list[dict], heading: str,
                   same: list[str] | None = None) -> list[str]:
    shown = entry.get("minimal", entry)
    oracle = shown.get("oracle", entry["oracle"])
    nib = shown.get("nib", entry["nib"])
    lines = [f"{heading} {entry['name']}（欄: {', '.join(sorted(nib)) or '?'}）", "",
             f"- text: {fenced(shown['text'])}", f"- keys: {fenced(shown['keys'])}"]
    if "viewport" in entry:
        viewport = entry["viewport"]
        lines.append(f"- window: {fenced(entry['settings'][-1])} visible_lines "
                     f"{viewport['visible_lines']} first_visible {viewport['first_visible']} "
                     f"line {viewport['line']} column {viewport['column']}")
    for field in sorted(nib):
        lines.append(f"- {field}: Vim {fenced(str(oracle[field]))} / Nib {fenced(nib[field])}")
    represented = [e["name"] for e in mismatches if e.get("represented_by") == entry["name"]]
    if represented:
        lines.append(f"- 同じ原因と見た件: {len(represented)}")
    if same:
        lines.append(f"- 同じ語の列の件: {len(same)}（{' '.join(same)}）")
    lines.append("")
    return lines


def summary_text(args, tally, rejected, skipped, mismatches) -> str:
    lines = [f"# Vim の差分 fuzz（seed {tally['seed']}・{tally['generated']} 件）", "",
             *settings_lines(args),
             "| 生成 | 拒否 | skip | 一致 | 不一致 | 既知 | 新規 |",
             "|---:|---:|---:|---:|---:|---:|---:|",
             f"| {tally['generated']} | {tally['rejected']} | {tally['skipped']} | "
             f"{tally['matched']} | {tally['mismatched']} | {tally['known']} | {tally['new']} |", ""]
    by_issue = Counter(entry["known"] for entry in mismatches if entry["known"] is not None)
    lines.append("## 既知（Issue ごと）")
    lines.append("")
    lines.extend(f"- #{issue}: {count}" for issue, count in sorted(by_issue.items()))
    if not by_issue:
        lines.append("- 0")
    lines.append("")
    reasons = Counter(entry["reason"].split(":")[0] for entry in rejected)
    lines.append("## 拒否の内訳")
    lines.append("")
    lines.append("理由: " + (", ".join(f"{k} {v}" for k, v in sorted(reasons.items())) or "0"))
    lines.append("")
    lines.append("拒否を出した語（前から測って最初に拒まれた語）:")
    lines.append("")
    culprits = Counter(entry["word"] for entry in rejected)
    lines.extend(f"- `{kind}`: {count}" for kind, count in culprits.most_common())
    if not culprits:
        lines.append("- 0")
    lines.append("")
    errors = Counter((entry["stderr"].split(":")[0] if entry["stderr"] else "(なし)")
                     for entry in rejected)
    lines.append("Vim のエラー番号: " + (", ".join(f"{k} {v}" for k, v in sorted(errors.items()))
                                        or "0"))
    lines.append("")
    fields = Counter(field for entry in mismatches for field in entry["fields"])
    lines.append("不一致の欄（1 件に複数の欄がありうる）: "
                 + (", ".join(f"{k} {v}" for k, v in sorted(fields.items())) or "0"))
    lines.append("")
    kinds = Counter()
    for entry in mismatches:
        if entry["known"] is None:
            words = entry["minimal"]["words"] if "minimal" in entry else entry["words"]
            kinds.update(set(words))
    lines.append("## 新規の不一致の鍵の種類（最小化した件はその語・ほかは全部の語）")
    lines.append("")
    lines.extend(f"- `{kind}`: {count}" for kind, count in kinds.most_common())
    if not kinds:
        lines.append("- 0")
    lines.append("")
    new = [e for e in mismatches if e["known"] is None and "represented_by" not in e]
    groups = word_groups(new)
    lines.extend(group_lines(groups))
    lines.append("## 新規の不一致（最小化した件・同じ語の列は最初の 1 件）")
    lines.append("")
    if not new:
        lines.append("新規の不一致は 0。")
        lines.append("")
    for group in groups:
        lines.extend(mismatch_lines(group[0], mismatches, "###", [e["name"] for e in group[1:]]))
    lines.extend(known_lines([(e, mismatches) for e in mismatches if e["known"] is not None],
                             "## 既知の不一致（規則ごと・最小の鍵列）"))
    if skipped:
        lines.append(f"skip: {len(skipped)}（{skipped[0]['reason']} ほか）")
    return "\n".join(lines) + "\n"


def known_lines(known: list[tuple[dict, list[dict]]], heading: str) -> list[str]:
    """The known cases by rule, each with the minimal keys and the words the rule read, so what a
    rule hides stays visible (#1365 review)."""
    lines = [heading, ""]
    for issue in sorted({entry["known"] for entry, _ in known}):
        lines.append(f"### #{issue}")
        lines.append("")
        for entry, mismatches in known:
            if entry["known"] != issue:
                continue
            shown = shrunk_of(entry, mismatches) or entry
            via = f"（{entry['represented_by']} の最小）" if "represented_by" in entry else ""
            lines.append(f"- {entry['name']}{via}: keys {fenced(shown['keys'])}・語 "
                         f"{fenced(' '.join(shown['words']))}・欄 "
                         f"{', '.join(sorted(shown.get('nib', entry['nib'])))}")
        lines.append("")
    if not known:
        lines.extend(["- 0", ""])
    return lines


def fuzz_seeds(args: argparse.Namespace) -> int:
    """`--seeds A-B`: each seed as `--seed` would into `<out>/seed-N/`, then the totals."""
    runs = [fuzz(args, seed, args.out / f"seed-{seed}") for seed in args.seeds]
    columns = ("generated", "rejected", "skipped", "matched", "mismatched", "known", "new")
    lines = [f"# Vim の差分 fuzz（seeds {args.seeds[0]}〜{args.seeds[-1]}・各 {args.count} 件）", "",
             *settings_lines(args),
             "| seed | 生成 | 拒否 | skip | 一致 | 不一致 | 既知 | 新規 |",
             "|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for run in runs:
        tally = run["tally"]
        lines.append(f"| {tally['seed']} | " + " | ".join(str(tally[c]) for c in columns) + " |")
    lines.append("| 計 | " + " | ".join(str(sum(r["tally"][c] for r in runs)) for c in columns)
                 + " |")
    lines.append("")
    by_issue = Counter(e["known"] for r in runs for e in r["mismatches"] if e["known"] is not None)
    lines.append("既知（Issue ごと）: " + (", ".join(f"#{k} {v}" for k, v in sorted(by_issue.items()))
                                         or "0"))
    lines.append("")
    lines.extend(known_lines([(entry, run["mismatches"]) for run in runs
                              for entry in run["mismatches"] if entry["known"] is not None],
                             "## 既知の不一致（全 seed・規則ごと・最小の鍵列）"))
    new = [(entry, run["mismatches"]) for run in runs for entry in run["mismatches"]
           if entry["known"] is None and "represented_by" not in entry]
    run_of = {id(entry): mismatches for entry, mismatches in new}
    groups = word_groups([entry for entry, _ in new])
    lines.extend(group_lines(groups))
    lines.append("## 新規の不一致（全 seed・最小化した件・同じ語の列は最初の 1 件）")
    lines.append("")
    for group in groups:
        lines.extend(mismatch_lines(group[0], run_of[id(group[0])], "###",
                                    [e["name"] for e in group[1:]]))
    if not new:
        lines.append("新規の不一致は 0。")
        lines.append("")
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"seeds {args.seeds[0]}-{args.seeds[-1]} -> {args.out / 'summary.md'}")
    return 0


def scrolloff_of(fixture: dict) -> int:
    """A viewport fixture's `set scrolloff=N` (0 without one: `-u NONE` Vim's default)."""
    return next((int(s.split("=")[1]) for s in fixture.get("settings", [])), 0)


def replayable_window(fixture: dict) -> bool:
    """A viewport fixture the replayer's 7 fields carry: no register, only `set scrolloff=` as
    settings, and only the four window keys (`wrap_columns` and the like would be measured wrong,
    #1233)."""
    return ("viewport" in fixture
            and not set(fixture) - {"name", "text", "keys", "settings", "viewport"}
            and set(fixture["viewport"]) <= VIEWPORT_KEYS
            and all(re.fullmatch(r"set scrolloff=\d+", s) for s in fixture.get("settings", [])))


def from_fixtures(args: argparse.Namespace) -> int:
    """The replayer's self-check on the first N plain fixtures (no settings/viewport/register), the
    first N viewport fixtures with `scrolloff` 0 and the first N with `scrolloff` above 0, so the
    replayer's `:set so=N` path is measured too (#1224・#1233)."""
    work = args.out / "work"
    work.mkdir(parents=True, exist_ok=True)
    fixtures = json.loads((ROOT / "tests" / "vim" / "fixtures.json").read_text(encoding="utf-8"))
    plain = [f for f in fixtures if not set(f) - {"name", "text", "keys"}][:args.from_fixtures]
    set_only = [f for f in fixtures if f.get("settings")
                and not set(f) - {"name", "text", "keys", "settings"}][:args.from_fixtures]
    windows = [f for f in fixtures if replayable_window(f)]
    flat = [f for f in windows if scrolloff_of(f) == 0][:args.from_fixtures]
    margined = [f for f in windows if scrolloff_of(f) > 0][:args.from_fixtures]
    windowed = flat + margined
    measured = [ORACLE.measure(work, fixture) for fixture in plain]
    # viewport の fixture は `settings` の欄を持たないことがある（余白 0・#1745）。欄を読むのは oracle の
    # 1 か所に任せる。
    measured += [ORACLE.measured_record(work, fixture) for fixture in set_only + windowed]
    results = replay(args.replay, work, measured)
    counts = Counter(result["status"] for result in results.values())
    for name, result in results.items():
        if result["status"] != "ok":
            print(f"{result['status']} {name} {result['fields'] or result['reason']}")
    total = len(plain) + len(set_only) + len(windowed)
    print(f"fixtures {len(plain)} + settings {len(set_only)} + viewport {len(flat)} (so=0) + {len(margined)} (so>0): "
          + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    return 0 if counts.get("ok", 0) == total else 1


def word_name(value: str) -> str:
    if value not in WORD_NAMES:
        raise argparse.ArgumentTypeError(f"{value!r} is not a word of the table "
                                         f"({' '.join(WORD_NAMES)})")
    return value


def known_names(value: str) -> list[str]:
    """`a,b,c` into names; a name is the longest word (or text object) that a comma or the end
    follows, so the words `,` and `;` read as they are (`;,,` is `;` and `,`)."""
    candidates = sorted(set(WORD_NAMES) | set(TEXT_OBJECTS), key=len, reverse=True)
    names, index = [], 0
    while index < len(value):
        name = next((c for c in candidates if value.startswith(c, index)
                     and (index + len(c) == len(value) or value[index + len(c)] == ",")), None)
        if name is None:
            raise argparse.ArgumentTypeError(f"no word of the table at {value[index:]!r}")
        names.append(name)
        index += len(name) + 1
    return names


def known_spec(value: str) -> tuple[str, tuple[str, ...]]:
    issue, separator, rest = value.partition(":")
    if not separator or not issue.isdigit() or not rest:
        raise argparse.ArgumentTypeError(f"{value!r} is not ISSUE:WORD,WORD")
    return issue, tuple(known_names(rest))


def seed_range(value: str) -> list[int]:
    match = re.fullmatch(r"(\d+)(?:-(\d+))?", value)
    if match is None or int(match.group(2) or match.group(1)) < int(match.group(1)):
        raise argparse.ArgumentTypeError(f"{value!r} is not A-B")
    return list(range(int(match.group(1)), int(match.group(2) or match.group(1)) + 1))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--count", type=int, default=100)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--seeds", type=seed_range, metavar="A-B")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--replay", type=Path, default=DEFAULT_REPLAY)
    parser.add_argument("--shrink", action="store_true")
    parser.add_argument("--exclude", type=word_name, nargs="+", action="extend", default=[],
                        metavar="WORD")
    parser.add_argument("--known", type=known_spec, action="append", default=[],
                        metavar="ISSUE:WORD,WORD")
    parser.add_argument("--no-known-defaults", action="store_true",
                        help="generator 6: do not sort DEFAULT_KNOWN's differences as known")
    parser.add_argument("--from-fixtures", type=int, metavar="N")
    parser.add_argument("--generator", type=int, choices=GENERATORS, default=GENERATOR_VERSION,
                        help="3 keeps generator 3's tables (its seeds give the same cases); "
                             "5 adds the viewport and the screen words (#1224); 6 adds <C-e> <C-y>, "
                             "{ } ( ), <Del> and register counts (#1353)")
    parser.add_argument("--change", action="store_true",
                        help="also compare Vim's change marks (modified, changed, undo; ADR 0181)")
    args = parser.parse_args()
    global CHANGE_MARKS
    CHANGE_MARKS = args.change
    if not args.replay.is_file():
        parser.error(f"no replayer at {args.replay}; build the nib_vim_replay target first")
    if args.from_fixtures is not None:
        return from_fixtures(args)
    if args.seeds is not None:
        return fuzz_seeds(args)
    fuzz(args, args.seed, args.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
