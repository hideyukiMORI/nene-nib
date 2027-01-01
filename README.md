# NeNe Nib

**A fast 5 MB text editor for Windows 11. Write like in Notepad, or press `Ctrl+Shift+Space` for a real Vim.**

<a href="https://apps.microsoft.com/detail/9nclgdtfq529?mode=direct&cid=github"><img src="https://get.microsoft.com/images/en-us%20dark.svg" width="200" alt="Get NeNe Nib from the Microsoft Store"></a>

[![Watch the 28-second NeNe Nib video on YouTube.](https://img.youtube.com/vi/xke9Ph3RQ3M/maxresdefault.jpg)](https://youtu.be/xke9Ph3RQ3M)

Videos of 1.2.0: [caret motion (61 s)](https://youtu.be/hyy7_ePLoRg) · [search in about a minute](https://www.youtube.com/watch?v=uF7mM3ryELA) · shorts: [caret](https://youtube.com/shorts/4Jn6RUnZoC4), [search](https://youtube.com/shorts/5xViByllpqE)

## Why Nib

- **Fast.** Text is on screen 100 ms after launch, and a 16 MiB file opens in 117 ms: 4.5× and 7.8× faster than
  Windows Notepad 11.2609 on the same PC, with default settings and the same window size ([measured with 1.1.0](#speed-and-memory)).
- **Small and light.** One 5.9 MB executable (5,903,872 bytes in version 1.4.0) with no runtime to install.
  After opening a 16 MiB file, 1.1.0 used about a third of the memory Notepad used.
- **Notepad or Vim, one key apart.** Edit the ordinary Windows way, or switch to a Vim written from scratch and
  replayed against real Vim 9.1 in thousands of tests: motions, operators, text objects, macros, registers, `:s`, `:g` and `map`.
- **Ready for code when you want it.** Connect a language server (off by default) for diagnostics, completion,
  hover, go-to-definition, references, symbols, parameter info, formatting, rename (F2, Vim `grn`) and quick fixes (Ctrl+.).
- **Made for large files.** UTF-8 files up to 1 GiB are read in the background, and a giant single line can be shown as a grid.
- **Find anything.** `Ctrl+P` lists tabs, bookmarks, recent files and folder files; `Ctrl+Shift+F` searches a whole
  project, with a preview of each hit.
- **Markdown preview.** Tables, alerts, task lists and colored code blocks next to the text.
- **Good with Japanese.** Japanese IME, Shift_JIS, UTF-8 and UTF-16 files, and a Japanese, English or Simplified Chinese interface.
- **Make it yours.** 125 themes, syntax colors for 26 languages, rainbow indent guides and bracket colors, marks for
  invisible characters, and optional caret motion and typing sparks.
- **Private.** Nib collects no personal information and makes no network connections of its own.

## 日本語

NeNe Nib は、Windows 11 用の約 5 MB の軽くて速いテキストエディタです。メモ帳のように普通に書くことも、`Ctrl+Shift+Space` で Vim の操作に切り替えることもできます。
起動から本文の表示まで 100 ms、16 MiB のファイルは 117 ms で、同じ PC のメモ帳より 4.5 倍と 7.8 倍速く表示します（同じ PC・初期設定・同じ窓の大きさ・メモ帳 11.2609 と比較・1.1.0 で計測・詳しくは下の「Speed and memory」）。
日本語入力、Shift_JIS、最大 1 GiB の UTF-8 ファイル、Markdown プレビュー、全文検索、125 種類のテーマ、言語サーバー（補完・定義へ移動・名前の変更・クイックフィックスなど）に対応しています。
1.3.0 では、不可視文字の表示、括弧の色分け、クイックフィックス、フォルダのブックマーク、マークの一覧が加わりました（見た目の 2 つは初期設定ではオフです）。
[Microsoft Store から入手できます](https://apps.microsoft.com/detail/9nclgdtfq529?cid=github)。[日本語の紹介動画（28 秒）](https://youtu.be/p6SaOZh6L-A)もあります。1.2.0 の動画は[キャレットの動き（61 秒）](https://youtu.be/Rofgz6c1d7o)と[検索の使い方（65 秒）](https://youtu.be/IHcKylsrUM0)です。

## Get it

- **[Microsoft Store](https://apps.microsoft.com/detail/9nclgdtfq529?cid=github)**: version 1.4.0, updated by the Store.
- **ZIP**: [v1.4.0](https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.4.0) on GitHub.

Requires Windows 11 x64. Built with C++23, plain Win32, Direct2D and DirectWrite, with no UI library. MIT licensed.

![NeNe Nib in Vim NORMAL mode: C++ with syntax colors, rainbow indent guides and the matching bracket marked.](docs/images/nib-1.2.0-vim.png)

<p>
  <img src="docs/images/nib-1.2.0-markdown.png" width="49%" alt="NeNe Nib shows a Markdown file with a table, task list and TIP alert next to its live preview.">
  <img src="docs/images/nib-1.2.0-search.png" width="49%" alt="NeNe Nib searches a project with Ctrl+Shift+F and previews the lines around the selected hit.">
</p>
<p>
  <img src="docs/images/nib-1.2.0-lsp.png" width="49%" alt="NeNe Nib lists completions from the clangd language server while typing C++ in Vim INSERT mode.">
  <img src="docs/images/nib-1.2.0-light.png" width="49%" alt="NeNe Nib wraps Japanese travel notes in ordinary mode with the GitHub Light theme and a Japanese interface.">
</p>

Screenshots of version 1.2.0 with the default font and size; [capture details](docs/quality/showcase-2026-11-27.md).

<details>
<summary>Full status of the published versions</summary>

> **Status (2026-12-18):** [v1.4.0](https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.4.0) (GitHub and the Microsoft Store) is the published build for Windows 11 x64; the ones before it were [v1.3.0](https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.3.0) (2026-12-05), [v1.2.0](https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.2.0) (2026-11-27) and [v1.1.0](https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.1.0) (2026-11-23).
> The first version, [v1.0.0](https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.0.0) (a GitHub pre-release, published 2026-11-17), has ordinary editing with Notepad-style find,
> replace, go to line, printing and date insertion; UTF-8, Shift_JIS and UTF-16 files (UTF-8 up to 1 GiB, read
> in the background); Japanese IME; 125 built-in themes; syntax colors for 25 languages; a Markdown preview with
> clickable task-list checkboxes; a side file explorer; two split panes; opt-in language-server diagnostics; and
> the Vim NORMAL / INSERT / VISUAL core (motions, operators, text objects, search, marks, the jump list, `.`
> repeat, macros, registers, blockwise VISUAL and `map`). Tabs in the title bar come back on the next start,
> Ctrl+P lists open tabs, bookmarks, recently closed files and files in the current folder, and F1 lists the
> editor's commands (files, tabs, view, encodings, find, print and more; Vim keys and copy / paste are not in that
> list). Its first frame appears about 40 ms after launch on the owner's machine (median 41.9 ms,
> [speed adoption record](docs/quality/speed-adoption-2026-10-18.md)), it autosaves every 30 seconds and offers a grid display
> for giant lines. The screen text is shown in Japanese, English or Simplified Chinese
> (`:set language=`), and there is an app icon, Vim `:s` with the multis, `\|` and groups in patterns, `gn` `gN` and
> INSERT `Ctrl-o`, and a last resort that backs up unsaved edits before an uncaught exception ends the process.
> Version 1.0.0 was built from main `80fd7a53` ([release record](docs/quality/release-1.0.0-2026-11-14.md)).
> Version 1.1.0 is built from the main commit named in its
> [release record](docs/quality/release-1.1.0-2026-11-17.md); what it adds to 1.0.0 is marked *new in 1.1.0*
> below: project-wide search (Ctrl+Shift+F, `:grep`) with a preview pane in Ctrl+P, a settings drawer
> (Ctrl+,), completion (Ctrl+Space, Vim INSERT Ctrl-n) and language-server hover and go-to-definition,
> Markdown tables, alerts, colored code blocks and links that are confirmed before they open, right-click menus
> in the text and on tabs, easymotion jumps with small labels, the full path of a tab shown on hover,
> `:set autoindent`, more Vim commands (`:s` with the `c` flag, `:d` `:y` `:g` `:v`, `\zs` `\ze`, NORMAL `s` `S`),
> preview wheel scrolling by pixels, lighter scrolling of long unwrapped lines, and fixes.
> Version 1.2.0 is built from the main commit named in its
> [release record](docs/quality/release-1.2.0-2026-11-25.md); what it adds to 1.1.0 is marked *new in 1.2.0*
> below: language-server references, symbols, parameter info, formatting and renaming (F2, Vim `grn`), one
> server per language that stays across tab switches (C and C++ share one), jumps between diagnostics,
> resizable split panes, choice lists and a clearer focus frame in the settings drawer, optional caret motion,
> typing sparks and indent guides, 16 more recognized languages, font sizes in steps of 0.5 pt, and fixes.
> Version 1.4.0 is built from the main commit named in its
> [release record](docs/quality/release-1.4.0-2026-12-16.md); what it adds to 1.3.0 is marked *new in 1.4.0*
> below. Version 1.3.0 ([release record](docs/quality/release-1.3.0-2026-12-02.md)) added, marked *new in 1.3.0*: marks for invisible characters and bracket colors (both off by default), language-server quick fixes
> (Ctrl+., Vim `gra`), Vim `shiftwidth` `expandtab` `shiftround`, a preview of font sizes and fonts before they
> are chosen, a list of Vim marks (`:marks`, `'` in Ctrl+P), bookmarks for root folders, Ex lines that are only a
> range (`:+2`, `:'a`), a manual in Japanese, English and Simplified Chinese ([`docs/manual/`](docs/manual/)), and fixes.

</details>

## Speed and memory

<a href="https://youtube.com/shorts/8rAQmeq9qfU"><img src="docs/images/nib-short-compare.png" width="200" align="right" alt="NeNe Nib and Windows Notepad open the same 16 MiB file side by side. Watch the 10-second video on YouTube."></a>

Three editors, the same files, measured the same way from outside the apps. Medians of 20 runs for time and 10 for memory.

| | NeNe Nib 1.1.0 | Sakura Editor 2.4.3 | Windows Notepad 11.2609 |
|---|---:|---:|---:|
| Open a 200-line file, until text appears | **100 ms** | 267 ms | 450 ms |
| Open a 16 MiB file, until text appears | **117 ms** | 383 ms | 908 ms |
| RAM after opening 200 lines | 14.1 MiB | **11.6 MiB** | 40.4 MiB |
| RAM after opening 16 MiB | **30.4 MiB** | 54.2 MiB | 88.7 MiB |
| Package size | **4.75 MB** | 5.62 MB | 18.55 MB |

One PC (Core i9-10850K, RTX 3090, Windows 11), default settings, the same window size, and files in the OS cache.
RAM is the private working set and excludes GPU memory. Sakura Editor is 3.61 MB without its help files, and its executable is
smaller than Nib's. Notepad's size excludes the runtimes it needs. See the [measurement record](docs/quality/editor-comparison-2026-11-23.md).

<br clear="right">

## Find your theme

![Eight NeNe Nib theme color samples, with four dark palettes above four light palettes.](docs/images/nib-theme-gallery.svg)

Start with eight favorites: Alloy Core, Code Rain, MonaLisa and Red for dark backgrounds;
Rosé Pine Dawn, Everforest Light, Gruvbox Light and GitHub Light for light backgrounds.

**[Explore the theme gallery](docs/design/colorschemes.html)** — download the HTML and open it in your browser.
Compare all 125 themes, filter by name or appearance, and select a card for a larger color preview.
The image and gallery show color samples, not application screenshots. The gallery works offline and starts
with the plain-text colors; its syntax colors are design samples, not the editor's syntax coloring.
[Theme names and sources](docs/design/2026-10-12-colorschemes.md) are also available as a text list.
All 125 themes are included in the published v1.0.0.

## What works today

Each line is one requirement of [SPECIFICATION.md](SPECIFICATION.md) (FR-NNN); the decisions behind it are in
[`docs/adr/`](docs/adr/README.md). Everything below is in the published v1.0.0 unless it says
*new in 1.1.0* (in version 1.1.0 and not in 1.0.0), *new in 1.2.0* (in version 1.2.0 and not in 1.1.0), *new in 1.3.0* (in version 1.3.0 and not in 1.2.0),
*new in 1.4.0* (in version 1.4.0 and not in 1.3.0), *new in 1.5.0* (in version 1.5.0 and not in 1.4.0) or *in review* (an open pull request, not on main). The current
tasks are in `docs/todo/current.md`; the measurements are in `docs/quality/gate-proofs.md` and the dated
records in `docs/quality/`.

- **FR-001 one `.exe`, no runtime dependency** — C++23 with clang-cl, Win32, Direct2D / DirectWrite. Done.
- **FR-002 ordinary editing** — piece table, multi-line, scrolling, selection, Ctrl+C/X/V, Ctrl+Z/Y, click to place
  the caret and drag to select (including reverse selection and scrolling outside the body); double-click selects
  a word and triple-click a line (VISUAL in Vim mode; *new in 1.5.0* a drag enters VISUAL there too, Alt+drag a
  block VISUAL, a drag after a double / triple click grows by words / lines, and Shift+click selects from the caret
  · #2188). *New in 1.4.0* (#2252): in ordinary mode,
  dragging selected text moves it (Ctrl at the release copies it, one Ctrl+Z takes it back; `features=no_dragdrop`
  or `:set nodragdrop` turns it off). Arrow keys and Delete group combining accents, Japanese
  voicing marks and common variation selectors; Backspace removes accents individually and a selector with its
  preceding code point ([ADR 0065](docs/adr/0065-ordinary-combining-character-boundaries.md)). Ctrl+V pastes HTML
  from the clipboard as Markdown into a Markdown document and as HTML into an HTML, JavaScript or TypeScript
  document; Ctrl+Shift+V always
  pastes plain text ([ADR 0157](docs/adr/0157-clipboard-html-pastes-by-document-language-through-one-core-converter.md)).
  Ordinary mode follows the Windows standard (decision D82): ↓ on the last screen row goes to the end of the
  text and ↑ on the first screen row to its start. Ctrl+← → stop at word boundaries measured on Notepad, and
  Ctrl+Backspace / Ctrl+Delete remove a word (or the selection). With a selection, an arrow without Shift moves
  from the selection's edge: ← collapses to its start and → to its end. The `:`, search and Ctrl+P lines do not
  yet move or delete by word.
- **FR-003 Vim editing** — NORMAL / INSERT / VISUAL from scratch, replayed against real Vim 9.1: 8502
  oracle-generated fixtures in `tests/vim/fixtures.json` and 428 wrapped-viewport fixtures in
  `tests/vim/wrap-fixtures.json` are checked by CTest, and a differential fuzzer (`eng/vim-fuzz.py`, fixed seeds)
  compares generated key sequences with Vim. Implemented:
  - motions `h j k l 0 $ ^ _ w b e W B E ge gE gg G {N}|`, `f F t T ; ,`, `%` and `{N}%`, `H M L`, Home / End
    (a character includes its combining marks); screen-row motions `gj gk g0 g$ gm gM` and `g_ g^`;
    `{ } ( )`;
  - scrolling Ctrl-d/u/f/b, PgUp / PgDn, `zt zz zb z<CR> z. z- z+ z^`, horizontal `zl zh zL zH zs ze` without
    wrapping; `Ctrl-e` `Ctrl-y`;
  - operators `d c y` + motion, `dd cc yy`, `D C Y`, `x X r` (and *new in 1.1.0* `s` `S`), `J gJ`, `~ g~ gu gU` (including non-ASCII letters),
    `> <` (shiftwidth 8 and noexpandtab by default; `:set sw=4 et` and `shiftround` change them, see below),
    `p P`, `Ctrl-a Ctrl-x` and VISUAL `g Ctrl-a`; counts multiply
    (operator × motion);
  - text objects `iw aw iW aW`, quotes, brackets (with the `b` / `B` aliases), `ip ap is as` and `it at`;
  - `i a I A gI o O` with counts, INSERT `Ctrl-w Ctrl-u Ctrl-r {register}` (*new in 1.5.0* also `Ctrl-g U`, which keeps the next
    left or right arrow within the line from breaking the insert, #2414), `gi`, `u` / Ctrl-r (*new in 1.5.0* with counts such as `3u`, #2474,
    and also Ctrl+Z / Ctrl+Shift+Z in any mode · #2188), `.` (also in VISUAL);
    *new in 1.1.0* `:set autoindent` (`ai`, off by default) copies the indent of the current line on Enter in INSERT
    and on `o` `O` `cc` `S`; *new in 1.4.0* INSERT `Ctrl-t` `Ctrl-d` (`0 Ctrl-d` `^ Ctrl-d`) indent the line one
    `shiftwidth` deeper or shallower, and `:set smartindent` (`si`, off by default, saved) indents after a line
    ending in `{` or starting with a `cinwords` word, puts a typed `}` back at its `{` line's indent and a `#` line
    at column 0, as in Vim (#2194);
  - `v V` and blockwise `Ctrl-v` (`o O $`, `d x y r`, `I A c C`, `> <`, `~ u U`, block `p P`, `.`), `gv`; a block
    `p P` whose column falls inside a wide character pads before it instead of splitting it;
    VISUAL `J gJ X D Y` and `C R s I A` as in Vim; VISUAL `p P` (characterwise, linewise and blockwise) replace
    the selection with the register text, and `P` leaves the registers unchanged;
  - registers: unnamed, named `"a`-`"z` / `"A`-`"Z`, numbered `"0`-`"9`, small delete `"-`, black hole `"_`,
    clipboard `"+` `"*` (and `:set clipboard=unnamed`, *on by default since 1.4.0*: `y` `d` `x` `c` without a register also write the Windows clipboard and `p` reads it; `:set clipboard=` turns it off, saved in the settings file (`settings.v8` in 1.4.0, `settings.v9` from 1.5.0); **Use Windows Clipboard for Vim Copy and Paste** in **Settings**), *new in 1.5.0* the read-only `".` (the last insert, typed again by `".p` and `Ctrl-R .`), `"/` (the last search) and `"%` (the whole path, as `:f` shows it, #769); macros `q @ @@` with counts (*new in 1.5.0* `q"` records into `"0` like `q0`, and `@.` runs the last insert); a replay by `.` or `@`
    stops after 100,000 keys, drops the rest and says so in one line (decision D75);
  - search `/ ? n N * #` with `hlsearch` and `incsearch` on by default (`:noh`, Ctrl-G / Ctrl-T while typing),
    (*new in 1.5.0*) search offsets `/pat/e` `/pat/s+1` `/pat/b-1` `/pat/+1` and chains `/pat/;/next/` as in
    Vim, kept by `n` `N` and dropped by `//` (#2469),
    `gn` `gN` select the last search's match (also after an operator: `cgn` + `.` changes the next one),
    `:set ignorecase` / `smartcase`, and Up / Down history on the `:` and search lines (*new in 1.1.0*: Ctrl-U
    deletes what is before the cursor and Ctrl-W the word before it on those lines, and Tab is typed as a
    character on the search line; *new in 1.4.0* `Ctrl-R {register}` and `Ctrl-R Ctrl-W` insert a register or the
    word under the cursor, `Ctrl-B` `Ctrl-E` go to the start and end, Ctrl+← → move by words and `Ctrl-P`
    `Ctrl-N` walk the history, and `@:` repeats the last `:` command, which the read-only register `":` holds, #2192); matchparen highlights
    the partner bracket (on by default); patterns (shared by search and `:s`) take a `magic` subset with `*`
    and the multis on one atom `\+ \= \? \{n} \{n,} \{,m} \{n,m}` and the shortest `\{-n,m}`
    ([ADR 0184](docs/adr/0184-vim-pattern-syntax-grows-in-stages.md) stage 1), the alternation `\|`, a multi
    on a group and `\%(\)` (stage 2), and *new in 1.1.0* `\zs` `\ze` (stage 3); `\v` and patterns across lines
    come in the next stages;
  - substitute `:[range]s/pat/rep/[g i I n e &] [count]` (ranges `%` `N,M` `.` `$` `'<,'>` `'a,'b` `.,.+N`,
    any non-letter delimiter, `&` `\0`-`\9` with `\( \)` groups, `~` `\r` `\u` `\U` `\l` `\L` `\e`),
    `:&` `:&&` `:~` and NORMAL `&` `g&`, one undo step each
    ([ADR 0168](docs/adr/0168-ex-substitute-family-is-one-edit-with-visible-preview.md)); *new in 1.1.0* the
    `c` flag asks `y n a q l` per match, and `:[range]d` `:[range]y`, `:g/pat/d` `:v/pat/d` and
    `:g/pat/s//rep/` work (a `c` flag inside `:g` is refused with a notice for now); *new in 1.4.0*
    `:[range]m {line}` `:[range]t {line}` (`:co`) `:[range]j[!] [count]` `:[range]> [count]` `:[range]< [count]`
    (`:>>` stacks) and `:[line]pu[!] [x]` (line `0`, character and block registers put as lines, `:pu +` reads
    the clipboard), each one undo step, and `:g/pat/m0` `m$` `m.` `t.` `t0` `t$` `j` `>` `<` inside `:g` `:v`
    (#2193), and `:[range]ret[ab][!]` rebuilds indentation and runs of blanks with Tabs or spaces as Vim does
    (#2231; *new in 1.5.0*: `:retab 4` rebuilds them for that Tab width and sets the file's `tabstop`, #2463); the typing preview and the other `:g` commands
    are planned;
  - a line with only a range moves the caret to that line like Vim: `:N` `:$` `:+2` `:-1` `:.+1` `:'a`
    `:1,3` `:1 2` `:%` (the last address wins, a line past the end lands on the last line, the caret goes
    to the first non-blank, and `''` is not set); `d:+2` `y:'a` use it as a motion. (*new in 1.5.0*) Search
    addresses (`:/pat/` `:?pat?` `:\/` `:\?` `:\&`) work here and in every command that takes a range
    (`:/a/,/b/d` `:/foo/s/x/y/` `:m/pat/`); like Vim they become the last search, and `:/pat/+1` keeps its
    line offset for `n` `N` (#2084);
  - marks `m{a-z}` with `'{a-z}` `` `{a-z} ``, `''`, `'.` and `'^` `` `^ `` (where INSERT was last left)
    ([ADR 0152](docs/adr/0152-vim-marks-are-document-values-adjusted-by-edits.md)); (*new in 1.3.0*) `:marks [names]` and `'`
    in Ctrl+P list the marks of the current document with a preview (choosing one jumps to its column and
    sets `''`, Ctrl+D / Ctrl+Shift+D on a row deletes that mark), and `:delm[arks] {names}` / `:delmarks!`
    delete them ([ADR 0197](docs/adr/0197-vim-marks-list-in-palette-gutter-letter-and-marks-file.md)); the jump list `Ctrl-o`
    `Ctrl-i` and the change list `g;` `g,` (in Vim mode Ctrl+O is the jump list, so opening a file is Ctrl+Shift+O);
    (*new in 1.5.0*) `:reg [names]` (`:di`), `:ju`, `:changes` and `:mes` list Vim's lines in the same Ctrl+P panel (`"` `<` `>` `|`),
    and `:f` / `Ctrl-G`, `:as` / `ga` and `:pw` show one line (#2193); `:k` `:ma` set a mark on a line, `:go` goes
    to a byte, `:ce` `:ri` `:le` align lines (also inside `:g`) and `:r {file}` reads a file in below a line (#2320);
    `:[range]sort[!]` sorts lines with `i` `u` `n` `x` `o` `b` `f`, `/pattern/` and `r` like Vim (#2435);
  - `:set relativenumber`, `:set scrolloff=`, virtual columns (Tab = `tabstop`, 8 by default; wide = 2), literal CR in LF files,
    Esc everywhere;
  - *new in 1.1.0* easymotion (FR-023, [ADR 0163](docs/adr/0163-easymotion-labels-visible-jump-targets-through-the-engine.md)):
    in NORMAL and VISUAL, `\\` (backslash twice) and then `w` `b` `e` (word starts and ends after or before the
    caret), `j` `k` (lines below or above), `l` (every visible word start), or `f` `F` `s` and a character puts a
    small label at the top-left of every visible target (decision D99); typing a label jumps there and sets `''`,
    Esc cancels. Words are split as `w` splits them, so Japanese text has targets too. Not after an operator
    (`d\\w`), and only in the active pane;
  - *new in 1.1.0*, a file that ends with a line break has as many lines as in Vim (`eol`): `G` `dd` `:$` `:%d` `:g/^$/d`
    `/^$` do not see an empty line after the final break, and the Vim mode does not draw one (the Basic mode
    still does); the saved bytes stay the same, lines added in Vim mode after deleting every line end in a
    break as in Vim, and text typed into an empty file is saved without one, as Nib has no `fixeol`
    ([ADR 0188](docs/adr/0188-vim-mode-sees-the-body-without-the-final-line-break.md));
  - `:set` takes Vim's short names (`hls is ic scs rnu so ws js cb et sw ts ww si`), several arguments in one line
    (`:set ic scs`; a wrong one stops the line and keeps the ones before it), `name?` `noname?` `name&`
    `name<` `name:val` `+=` `-=` `^=`, and `:se` `:setl` `:setg`; `:set nowrapscan` stops searches at the end
    of the text; (*new in 1.5.0*) `:set nojoinspaces` makes `J` and `:j` put one space after a sentence end
    instead of Vim's two (#2367); `magic` (the value Nib always has) is accepted and
    `nomagic` is refused (#1561); (*new in 1.5.0*) `:set all`, `all&` and `:set` alone say they are not supported yet; (*new in 1.5.0*) every other Vim option name is accepted with a
    one-line notice (no effect in Nib / not supported yet, values still checked), Nib's own fixed values
    (`laststatus=2` `ruler` `hidden` ...) are accepted silently (other values with a notice), options that would change how the text is
    read or saved (`fileencodings` `binary` ...) are refused with the reason, and unknown names give
    `E518: Unknown option: <name>` (#2336, [ADR 0207](docs/adr/0207-set-takes-every-vim-option-name-from-one-measured-table.md));
  - *New in 1.3.0*: `:set shiftwidth=` (`sw`; `0` follows `tabstop`), `expandtab` (`et`) and `shiftround` (`sr`) change
    `> <` (lines, VISUAL and blocks) and the indent `autoindent` writes, as in Vim (#2088). *New in 1.4.0*: they are saved in
    `settings.v9` (also as **Editing Indent Width** and **Indent: Spaces / Tabs** in **Settings**; a command that cannot be saved is refused);
    Nib starts with `sw=8 noet nosr`. *New in 1.4.0*: `:set softtabstop=` (`sts`, saved) and the INSERT `Tab` and
    `Backspace` keys follow `expandtab` and `softtabstop` as in Vim (#1991).
  - *New in 1.5.0*: `:set tabstop=` (`ts`, 1 to 9999, 8 unless changed, saved; **Tab Width** in **Settings**) changes the
    width of a Tab on screen, in column motions, blocks, `> <`, INSERT and `:retab`, in both modes, and `:setlocal`
    changes `ts` `sw` `et` `sts` for one file without saving (#2463,
    [ADR 0196](docs/adr/0196-vim-indent-shiftwidth-expandtab-shiftround-from-the-window.md)).
  - `:set whichwrap=` (`ww`, Vim's default `b,s`) chooses which of `<BS>` `<Space>` `h` `l` `<Left>` `<Right>` `~` and
    the INSERT arrows cross to the next or previous line, as in Vim (#2213). *New in 1.4.0*: it is saved in the settings file (`settings.v8` in 1.4.0, `settings.v9` from 1.5.0; a command that cannot be saved is refused).
  - *new in 1.5.0*: `showcmd` (`sc`, on by default as in Vim) shows the pending keys of NORMAL and VISUAL
    (`2d` `"a` `^W`, as Vim writes them, also while a `map` waits for its left side) and the VISUAL size (`5`,
    `2-6` for 2 characters in 6 bytes, `3` lines, `3x5` for a block) at the right of the status bar, left of the
    line and column; the status bar guide steps aside while it shows. `:set noshowcmd` or **Show Pending Keys**
    in **Settings** turns it off (`features=no_showcmd`) (#2356).
  - *new in 1.5.0*: nine keys work differently in Vim and in Windows (`Ctrl+X` `Ctrl+V` `Ctrl+A` `Ctrl+Y` `Ctrl+F`
    `Ctrl+O` `Ctrl+W`, `Tab` and the IME). The first time you switch to Vim mode, Nib asks which way they should work;
    until you answer they work as in Vim (Esc keeps Vim and Nib asks again after the next start). The answer applies
    in NORMAL, VISUAL and INSERT, is saved (`vim_keys`) and can be changed with **Vim Mode Keys** in **Settings**.
    With **Use Windows keys**, those keys cut, paste, select all and so on, the Vim functions on them are not
    available (such as the `Ctrl-w` pane commands) and NORMAL does not turn the IME off; `Ctrl+Q` starts a block
    VISUAL with either answer (#2476,
    [ADR 0210](docs/adr/0210-overlapping-vim-keys-follow-one-answer-through-the-key-table.md)).

  Basic Ex `:w`, `:q`, `:q!`, `:wq`, `:x` and `:{N}` work on the current tab. `:q` refuses unsaved changes;
  `:wq` always writes, while `:x` writes only changes. These saves accept filenames: `:w name` names an
  untitled document or writes a copy while retaining a named document's unsaved state; `:saveas name`
  changes its name after successful saving. Existing other files are protected unless `:w! name` or
  `:saveas! name` is used. Japanese names, spaces and relative paths (from the process working folder) work;
  filename expansion is planned. Failed writes keep the old name and tab open (D39). See
  [ADR 0067](docs/adr/0067-ex-filenames-share-atomic-save-policy.md).
  *new in 1.4.0*: NORMAL `ZZ` is `:x` and `ZQ` is `:q!` (the same path; counts are ignored as in Vim),
  `:up[date]` writes only when the document changed, `:qa[ll]` / `:quita[ll]` close every tab and the window but
  refuse with Vim's E162 while any tab is unsaved, and `:qa!` closes them all without saving (#2190).
  *new in 1.5.0*: `:wa[ll]` writes every named unsaved tab without switching tabs (tabs that cannot be written,
  have no name or changed outside stay unsaved and one line names the first and counts the rest), `:wqa[ll]` /
  `:xa[ll]` close the window only when nothing is left, **Save All** does the same from the F1 list and the tab
  menu, and `:qa` `:qa!` `:wqa` `:xa` close the window like × so the next start restores the tabs (#2202,
  D160).
  *new in 1.4.0*: saving checks first whether another app changed or deleted the file since it was opened or
  last saved (its size and last-write time, then the text if only the time moved); if so it writes nothing and
  asks Save As... / Overwrite / Reload the Outside Version / Cancel, or Recreate It Where It Was / Save As... /
  Cancel for a deleted file. `:e!` and **Reload** in the F1 list read the file again as one undo step, and a
  bare `:w!` (and `:wq!`, `:x!`, `:up!`) overwrites without asking (#2166,
  [ADR 0202](docs/adr/0202-outside-file-changes-are-checked-by-stamp-and-reloaded-as-one-edit.md) stage 1).
  *new in 1.5.0*: coming back to the window from another app (and `:checktime`, or **Check for Outside Changes** in the F1 list)
  checks the open files too: a tab without unsaved changes is reloaded as one undo step with a one-line notice,
  a tab with unsaved changes keeps its text and shows `△` before its title, a deleted file's title is struck
  through, and other tabs are compared when you switch to them. `:set noautoread` (`features=no_autoread`) turns
  off the reload without asking; saving still asks (#2327, stage 2).
  Not yet: uppercase marks `'A`-`'Z`, the other `:g` `:v` commands (FR-027; `:y` `:pu` and `:m` `:t`
  with a destination other than `0` `$` `.` inside `:g`), a search as the `:m` `:t` destination, the print
  flags after `:j` `:>` `:<`, Vim's `'[` `']` marks, the registers `"#` `"=`,
  NORMAL `R` and VISUAL `S` (reserved for surround; Vim changes the lines),
  the rest of commentary (`gcgc`, `gcu`, the `gc` text object) and surround (FR-024).
- **FR-004 one toggle** — the status bar switches "通常 | Vim" ("Basic | Vim" in English and "标准 | Vim" in
  Simplified Chinese, decision D89), and so does `Ctrl+Shift+Space` in either mode (D61). Done.
- **FR-005 tabs in the title bar** — several tabs in the band: click to switch, × and middle click to close, `+` to
  add, a list behind `∨` when they overflow. Ctrl+T, Ctrl+Tab (most recently used order), Ctrl+F4; Vim `gt` `gT`
  and `:tabnext` `:tabprevious` `:tabnew` `:tabclose` `:tabs`; *new in 1.4.0* `:tabedit {file}` `:tabfirst` `:tablast`
  `:tabonly` `:tabmove`, `:bnext` `:bprevious` `:bfirst` `:blast` `:bdelete` `:enew` read as tab commands, and
  `Ctrl-^` / `g<Tab>` for the tab used before; `:split` `:vsplit` `:new` `:vnew` `:close`, `Ctrl-W n` and
  `Ctrl-W x` (#2191). *New in 1.5.0*: `:tabedit` `:tabnew` `:split` `:vsplit` `:new` `:vnew` with a name that does
  not exist yet open an empty document of that name, and `:w` creates the file (#2251); `:e {name}` offers it as a
  **New file** row at the end of the palette, and `NeNeNib.exe new.txt` starts with it (#2538). `:close` or
  `Ctrl-W c` with one pane closes the tab, and on the last tab it reports E444 like Vim (D199, #2535).
  *New in 1.5.0*: opening a file that is already open under another name (a junction, a symbolic link or a short 8.3
  name) goes to its tab and says so in one line (#2352).
  *New in 1.1.0*: resting the pointer on a tab
  shows its full path in a small tip under it after the Windows hover time (a long path is cut in the middle
  with …, and no tip while the window is inactive; decision D98). *New in 1.1.0*: a right-click on a tab
  (also on its ×) opens a menu with Reveal in File Explorer, Copy Path, Copy File Name, Save, Save As, Close Tab,
  Close Other Tabs and Close Tabs to the Right (D98; the same look as the text menu, in either mode; the path
  items are dimmed on an untitled tab). Closing several tabs asks about each unsaved one and stops on Cancel.
  Reveal in File Explorer, Copy Path, Copy File Name, Close Other Tabs and Close Tabs to the Right are also in
  the F1 list for the active tab, without a key
  ([ADR 0078](docs/adr/0078-operations-are-one-table-for-keys-and-the-f1-list.md)). The menu does not open
  from the keyboard (Shift+F10 and the menu key open the text menu). Done. *New in 1.5.0*: drag a tab sideways to
  reorder it; it swaps places as the pointer passes the next tab's center, Esc puts it back, an overflowing band
  scrolls when the pointer goes past its end, and the most recently used order does not change (D182, #2437).
  Split panes (decision D64, [ADR 0148](docs/adr/0148-split-keeps-the-active-pane-path-and-parks-the-other.md)):
  Ctrl+\ splits side by side and Ctrl+Shift+\ one above the other, F6 moves to the other pane and Ctrl+Shift+F4
  closes it; Vim uses `Ctrl-w {s v w W p h j k l c q o}` and `:only` (*new in 1.5.0*: the second key also works with
  Ctrl held, as in `Ctrl-w Ctrl-s`, #2219). Two panes at most; the layout is not
  restored on the next start. *New in 1.4.0*: the pane you are working in has a line along its top edge (in the theme's
  highlight color) and the other text pane is slightly dimmed (a preview pane is not); the line goes away while the
  focus is in the explorer, Ctrl+P or another panel (#2233). *New in 1.2.0*: dragging the border resizes the panes (double-click makes them
  equal again and Esc cancels a drag), as do Vim `Ctrl-w > < + - = _ |`, `:resize` and `:vertical resize` and
  the F1 operations Enlarge Pane, Shrink Pane and Equalize Panes (no key); the sizes last until the window
  closes. Enlarge / Shrink Pane move by `pane_resize_step` (`:set paneresizestep=`, 5 by default, 1–40, also
  a row in the settings panel). Vim `Ctrl-w > < + -` without a count move one cell like Vim unless
  `:set paneresizestepvim` makes them follow that step; a count always wins.
- **FR-006 Ctrl+P** — opens with an empty input and lists the open tabs, bookmarks, recently closed files and
  files in the current folder, fuzzy-matched by name and then by folder. A leading mark narrows the list:
  `#` tabs, `*` bookmarks, `@` history, `/` the current folder, `:` the settings commands (see below),
  `?` the operation list and (*new in 1.1.0*) `!` project-wide search (FR-026, below), and (*new in 1.2.0*)
  `^` language-server diagnostics, `&` references and `%` symbols (FR-021, below). Closed files are kept in a history of up to 100 files; a file that no longer exists
  is reported in one line and dropped from the history. The palette takes Japanese input: it opens with the IME
  off and leaves it to the user after that, and matching walks code points, so a character never matches
  inside the bytes of another. Files in the current folder arrive in the background. Open tabs, bookmarks and
  history entries are not repeated, and hidden, system and known non-text files are excluded. Unknown
  extensions and extensionless names remain available. After 8192 files have been read, a notice stays visible
  until the palette closes. Vim `:e` / `:edit` opens the same all-files palette (*new in 1.5.0*: with a **New file** row for a name that does not exist yet); `:b` / `:buffer` and
  `:ls` / `:files` / `:buffers` show open tabs. Arguments seed the search (`:b memo` filters tabs); press Enter
  to choose a result. See [ADR 0064](docs/adr/0064-ex-file-commands-open-the-shared-palette.md).
  *New in 1.1.0*: a `:set` line typed with its value in the `:` list (`set so=2`, `set ft=python`) works as on the
  Vim `:` line, and the list has a preview pane (decision D96,
  [ADR 0189](docs/adr/0189-finder-preview-pane-and-waiting-effect.md)): for a tab, a history or folder file or a
  search hit, it shows the text around the hit or the start of the file, right of the list, or below it when
  the window is too narrow. Ctrl+Shift+P while the list is open cycles right → below → off, and the choice is
  saved (`finder_preview`). Open tabs show their unsaved text; files that are not open are read on the
  background worker (up to 16 MiB; a cloud file that is not on this PC yet is not downloaded).
- **FR-007 Markdown preview** — Ctrl+Shift+M shows the rendered Markdown document in the other pane and hides it
  again; the F1 operation "Markdown Preview (Full)" (「Markdown プレビュー（全面）」 in Japanese) or `:preview full` shows it over the whole body, where
  text can be selected and copied but not edited (`:preview side`, `:preview off`). Ctrl+Shift+M
  cycles closed → side pane → full view → closed (D77). Parsing uses md4c 0.5.2 (CommonMark) and the drawing is
  the editor's own ([look](docs/design/2026-10-21-markdown-preview-look.md),
  [ADR 0155](docs/adr/0155-markdown-preview-sits-in-the-other-pane-with-ticketed-port-and-tick.md)).
  *New in 1.1.0*: tables (horizontal rules only, column alignment), GitHub alerts (`> [!NOTE]` and the other four
  kinds, a colored bar and title; D103), `~~strikethrough~~`, bare URLs, every HTML5 named entity and a front
  matter block are drawn ([look](docs/design/2026-11-18-markdown-table-and-alert-look.md)). A table wider than
  the pane gets a thin bar under it and scrolls sideways by dragging the bar, clicking its track, Shift+wheel or
  the horizontal wheel over the table (D107, [look](docs/design/2026-11-19-markdown-wide-table-scroll.md)).
  Fenced code blocks are drawn in the editor's syntax colors, chosen by the first word of the info string
  (a language name, a file extension such as `py` or `ts`, or an alias such as `c++`); long blocks are colored in
  pieces of 64 lines, and unknown languages and blocks without an info string stay in one color (`:syntax off`
  does not apply to the preview, D105). A click on a link opens a small card under it with the real destination
  (host in bold): Enter opens `http` / `https` in the default browser, `mailto:` in the default mail app and a
  text file in a new tab, Esc cancels and Ctrl+C copies the destination; programs and unknown kinds are not
  opened (D106, [look](docs/design/2026-11-19-markdown-link-confirm-look.md)). A `#heading` link jumps to that
  heading with GitHub's anchor names, and `''` jumps back
  ([ADR 0151](docs/adr/0151-md4c-vendored-as-third-party-target-with-digest-check.md)).
  Local images (PNG, JPEG, the first frame of a GIF, BMP; D79) are drawn in the text flow,
  shrunk to the pane width but never enlarged; web images and images that cannot be read stay as
  `[画像: alt]` (`[Image: alt]` in English, `[图片：alt]` in Simplified Chinese). A retained paragraph is laid out once and redrawn without changing its formatting, so scrolling
  with the preview open does not stall; the first display of a very long paragraph still takes a moment.
  *New in 1.1.0*: the wheel moves the preview by pixels on every notch, also inside a long element such as a long
  code block, a paragraph written as one line, an image or a table (1.0.0 moved the picture only when the element
  at the top of the pane changed; [ADR 0155](docs/adr/0155-markdown-preview-sits-in-the-other-pane-with-ticketed-port-and-tick.md)).
- **FR-008 encodings and line endings** — UTF-8, UTF-8 BOM, Shift_JIS and UTF-16 LE / BE with BOM
  ([ADR 0149](docs/adr/0149-utf16-with-bom-is-read-and-written-back.md)); UTF-32 is refused. CRLF / LF are kept as
  read. The encoding and line ending for saving can be chosen by clicking them in the status bar, with
  `:set fenc=` / `:set ff=`, or from F1. Unsaved mark and "save?" prompt; the prompt has its own
  button labels. Unsaved edits are autosaved every 30 seconds and offered back once on the next start after the
  process ends abnormally ([ADR 0137](docs/adr/0137-autosave-every-30-seconds.md)). If an uncaught C++ exception
  is about to end the process on the window thread, Nib backs up the unsaved edits once more and then ends the
  default way, so the next start offers them back (the last resort, #1625). *New in 1.5.0*: saving a file opened
  through a symbolic link writes to the file the link points to and keeps the link (#2329). Done.
- **FR-009 tab restore** — starting without a file argument brings back the previous tabs (saved files only): their
  order, the tab in view, caret and scroll position. Only the tab in view is read at startup; the others are read
  when first viewed, and a missing file is dropped with a one-line notice. Done; the window position and size are under FR-011.
- **FR-010 bookmarks and jump list** — `Ctrl+D` in ordinary mode and `Ctrl+Shift+D` in Vim mode toggle a
  bookmark for the current named file or the file selected in Ctrl+P. Vim `Ctrl+D` keeps its half-page motion.
  `*` in Ctrl+P shows bookmarks, including open tabs, without duplicate rows. Up to 1024 registrations are
  persisted in `%LOCALAPPDATA%/NeNeNib/bookmarks.v1`; missing files remain registered and can be removed from
  the list. Read/write failures leave the previous list intact and show a one-line notice. The root folder can
  be bookmarked too (**Bookmark Current Folder** in F1, kept in `folders.v1`): folders come first in `*`, and
  choosing one switches the root; a missing folder stays registered with a one-line notice (#1978 stage R1,
  [ADR 0198](docs/adr/0198-root-folder-bookmarks-in-palette-with-folder-listing-preview.md)). The taskbar jump
  list is planned.
- **FR-011 look** — frameless window with an opaque tab band as its title bar, follows the OS light / dark theme (Alloy Core
  in dark mode, a neutral gray with an orange accent in light mode),
  one paint per frame. The window asks for square corners and no Mica backdrop is applied (decision D86; a rounding of about 4 px
  remains, #1496); a
  window that is not maximized resizes from all edges and corners, including the top-right corner and a 4 DIP
  strip along the top of × □ ＿, while a maximized window and edges touching the monitor's edge leave those
  pixels to the buttons, so a pointer thrown into the screen corner still hits ×. Done.
  *New in 1.4.0*: the window opens where it was last closed, with the same size and maximized state
  (kept in `window.v1`, on by default). `:set norestorewindow` (`rsw`) or "Remember Window Position and Size" in
  F1 turns it off; a record that no longer has a grabbable title band on any screen (a monitor removed, a
  smaller work area) opens at the default place instead
  ([ADR 0199](docs/adr/0199-window-placement-is-recorded-on-close-and-fitted-by-one-pure-function.md)).
  *New in 1.4.0*: F11 (or "Toggle Full Screen" in F1, in either mode) spreads the window over the whole monitor
  with the tab bar, status bar and explorer still shown; F11, a double-click on the bar or □ goes back (maximized
  if it was), and closing while full screen remembers the place from before.
  *New in 1.5.0*: Zen mode ("Toggle Zen Mode" in F1, in either mode) hides the tab bar, status bar, line numbers,
  explorer and minimap and centers the text at 80 columns with one small line at the bottom (mode, line, character count, notices
  and the `:` line); pressing a do-nothing Esc twice comes back. It works apart from full screen and is never saved
  ([ADR 0208](docs/adr/0208-zen-hides-the-chrome-through-the-same-layout-functions-and-is-never-saved.md)).
  *New in 1.4.0*: idle play — after about 5 minutes untouched on the start screen, one of the plays turned
  on appears: the letters of the title and the listed names fall as ink drops and gather at the bottom,
  a pen nib writes them with an orange line, or the start screen letters unravel, drift and come back
  from the left as if decoded (each on by default and never the same twice in a row with two or more on;
  `:set noidleplay_ink` / `:set noidleplay_pen` / `:set noidleplay_unravel` choose, `:set noidleplay` or
  "Idle Play" in the
  settings drawer turns it off). Any key, mouse move or click stops it and the key still reaches the start
  screen; it does not start on battery, under a full screen app or a remote session, or while Windows
  animation effects are off (decision D135,
  [ADR 0203](docs/adr/0203-idle-play-on-the-start-screen-is-a-signal-a-pure-scene-and-the-one-animation-timer.md)).
  *New in 1.2.0*: `:set caretmotion` (off by default, also in the settings drawer) lets the caret trail
  behind as it moves, with a soft edge; `:set caretmotiontime=` sets the time (120 ms by default, 40–300). It
  does not move while Windows animation effects are off or the IME is composing (decision D108,
  [ADR 0192](docs/adr/0192-caret-motion-trails-behind-the-caret.md)).
  *New in 1.2.0*: `:set caretsparks` (off by default, also in the settings drawer, independent of the
  motion) scatters a few small sparks from where each character is typed; they fade within about 420 ms and
  do not appear for pastes, replays, `.`, undo or caret moves, nor while Windows animation effects are off or
  the IME is composing (#1979).
  *New in 1.5.0*: `:set typewriter` (off by default) plays a key sound for each typed character and a carriage and
  bell for Enter, once the frame is on the screen; `:set typewriter_office` and `:set typewriter_electric` choose
  another type. The sounds were made for Nib from scratch by waveform synthesis in Python
  (`eng/render-typing-sounds.py`), with no recording and no outside material, and are
  embedded in the exe (#2249, [ADR 0211](docs/adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md)).
- **FR-012 Japanese IME** — IMM32; the composition is drawn in place and committed as one intent; Vim NORMAL turns the
  IME off, INSERT turns it back on (*new in 1.5.0*: not with **Use Windows keys**, under FR-003). The Ctrl+P palette and the Vim `:` and search lines take a composition: they
  open with the IME off and leave it to the user (D32, D57). Done.
- **FR-013 1 GB files** — UTF-8 files up to 1 GiB are read on the background worker with a one-line "loading"
  notice, so other tabs stay usable; Shift_JIS and UTF-16 open up to 64 MiB
  ([ADR 0159](docs/adr/0159-documents-open-through-one-read-port-that-completes-on-the-worker.md)). Saving and
  whole-document search are still synchronous, and documents above 64 MiB are not autosaved.
  Lines longer than 16,384 characters ask whether to use a grid display (`:set display=grid` / `:set display=text`,
  [ADR 0140](docs/adr/0140-giant-lines-open-as-grid-after-asking.md)). *New in 1.5.0*: the buttons of the question
  are **Show as Grid** and **Show as Is**, and they take no answer for about half a second after it appears, so keys
  you are still typing do not answer it (#2553).
- **FR-014 Per-Monitor v2 DPI** — declared in the manifest; DIP to pixel conversion is integer-only in the core.
- **FR-015 speed** — targets on the owner's machine (decision D51, 2026-10-16): startup 50 ms, window visible
  40 ms, one keystroke 1 ms, 200 keystrokes 3 ms, open a 16 MiB file 60 ms, 200 keystrokes in 16 MiB 3 ms.
  The gate is separate from the targets: eight Release benchmarks in `eng/measure-speed.py` compare against the
  per-machine references in `eng/perf-reference.json` and fail on regression. The references adopted on
  2026-10-18 ([record](docs/quality/speed-adoption-2026-10-18.md)) are startup 41.9 ms, window visible 32.4 ms,
  one keystroke 0.64 ms, 200 keystrokes 2.16 ms, open 16 MiB 49.8 ms, 200 keystrokes in 16 MiB 2.34 ms, a
  keystroke in a 5000-file palette 1.73 ms and in a long line 1.57 ms. Optional benchmarks run only when
  `--bench <name>` names them: giant lines, 512 MiB / 1 GiB files, the preview, syntax colors, split panes,
  matchparen, and the language server, which is judged apart from the eight (D60). Run on demand and in `-Full`;
  merge CI does not measure.
- **FR-016 colorscheme and syntax colors** — 125 built-in themes plus up to 128 user themes from
  `%LOCALAPPDATA%/NeNeNib/themes/<name>.v1.theme`; `:colorscheme <name>` / `system`, Tab completion, Ctrl+P
  (the focused candidate previews its colors). Done.
  Includes all 28 Vim standard names, VS Code defaults, popular IDE palettes, MonaLisa,
  and 37 original film-inspired palettes. Each has a separate gutter background.
  [Catalog and sources](docs/design/2026-10-12-colorschemes.md) ·
  [Interactive color study](docs/design/colorschemes.html) (open the downloaded HTML locally).
  Syntax colors cover 26 languages chosen by file extension: C, C++, C#, Rust, Go, Python, JavaScript,
  TypeScript, JSON, YAML, TOML, INI, XML, HTML, CSS, Markdown, PHP, SQL, Lua, PowerShell, shell, CMake,
  Dockerfile, GDScript, Godot resources and (*new in 1.5.0*, #2263) Visual Basic. *New in 1.2.0*: Java, Kotlin, Dart, Zig, Terraform, Makefile,
  Batch, Ruby, Swift, Scala, Haskell, Elixir, R, Perl, Vue and Svelte are recognized as languages
  (status bar, `:set ft=`, `lsp.<language>.command`) and stay uncolored for now. *New in 1.5.0*: Visual Basic
  (`.vb` `.bas` `.cls` `.frm` `.vbs`, `:set ft=vb`) is colored and comments with `'`. The language shows at the right of the status bar;
  `:set filetype=` / `:set ft=` changes it and `:syntax on|off` switches coloring for the document
  ([ADR 0156](docs/adr/0156-syntax-colors-are-column-spans-lexed-from-200-lines-above-and-drawn-by-cutting-glyph-runs.md)).
- **FR-017 font size** — `Ctrl` + `+` / `-` / `0`, Ctrl + wheel (8–40 pt; *new in 1.2.0*, in steps of 0.5 pt
  from the keys, the wheel, F1 and the settings drawer), `:set fontsize=` and `:set guifont=`
  (`:set guifont=<name>` without `:h<pt>` keeps the current size for an installed font name; in Ctrl+P and on the `:` line the focused size or font
  previews in the text before `Enter`; `set fontsize=` lists the 0.5 pt steps; [ADR 0150](docs/adr/0150-palette-selection-scrolls-at-the-edge-and-previews-colorschemes.md)),
  persisted in `%LOCALAPPDATA%/NeNeNib/settings.v9` (v4 added `ui_language`, `lsp`, `explorer`, `root`, `features` and optional `lsp.<language>.command` lines; *new in 1.1.0*, v5 keeps every v4 key and adds `autoindent` and `finder_preview`; *new in 1.2.0*, v6 keeps every v5 key and adds `caret_motion`, `caret_motion_time`, `caret_sparks`, `pane_resize_step`, `pane_resize_step_vim` and the indent guide keys `indent_guide_style`, `indent_guide_color_count`, `indent_guide_highlight_current` and `indent_guide_width`; *new in 1.3.0*, v7 keeps every v6 key and adds the invisible character keys `list_eol`, `list_tab`, `list_wide_space` and `list_space`; *new in 1.4.0*, v8 keeps every v7 key and adds `shiftwidth`, `expandtab`, `shiftround`, `softtabstop`, `smartindent`, `whichwrap` and `clipboard`; *new in 1.5.0*, v9 keeps every v8 key and adds `tabstop` and `vim_keys`; limit 16 KiB). The previous v8/v7/v6/v5/v4/v3/v2/v1 files are read only when newer versions are absent and are preserved; `settings.v8` is the file 1.4.0 reads and writes, `settings.v7` is the file 1.3.0 reads and writes, `settings.v6` is the file 1.2.0 reads and writes, `settings.v5` the file 1.1.0 reads and writes, `settings.v4` the file 1.0.0 reads and writes. Done.
- **FR-018 operation list and hints** — F1 (or `?` in Ctrl+P) lists available operations with their names,
  descriptions and shortcuts; type to filter, then press Enter to run one. Operations without a key in a mode,
  such as find and replace in Vim mode or printing, run from here. An untouched untitled document
  shows three shortcut hints. Otherwise, the status bar shows compact hints when space permits.
  `:set noguide` hides both; `:set guide` restores them. Done. The operation "About NeNe Nib"
  and Vim's `:version` show the version, copyright and GitHub address in one status line, and the start screen
  shows the version beside its title and the copyright and address under the shortcuts (text only, never a link).
- **FR-019 wrapping** — on by default. `:set wrap` / `:set nowrap` (also in Ctrl+P settings) changes the display
  without inserting newlines. Ordinary Up/Down, Home/End and pages follow screen rows; Vim `j/k` and `0/$` keep
  logical-line meaning, `gj gk g0 g$` follow screen rows, and H/M/L and page motions use the wrapped viewport.
  Selection, IME composition and hit testing share the body layout. Per-tab wrapped scroll positions are saved
  in `session.v2`; an existing v1 is read and preserved. *New in 1.1.0*: with `nowrap`, a wheel notch over long
  lines no longer rebuilds each line's display text, and Vim page motions such as `<C-f>` lay out each line once
  instead of twice.
- **FR-020 file drop** — drop one or more files from Explorer onto the window to open them in tabs, in either editing mode. Unsaved tabs are kept; a file already open selects its existing tab. A file that cannot be read reports the existing error and the remaining files are still opened. Directories are not opened as documents.
- **FR-021 language server** — off by default (D60). With `lsp=on` and a `lsp.<language>.command=` line in
  `settings.v9`, the editor starts that server (tried with clangd) and shows its diagnostics: wavy underlines, an
  `E2 W1` count at the right of the status bar and the message under the caret. `:set lsp` / `:set nolsp`
  switches it, and untitled documents are not sent
  ([ADR 0160](docs/adr/0160-language-server-io-is-one-port-with-overlapped-pipes-and-a-core-json-rpc-framer.md),
  [ADR 0161](docs/adr/0161-language-server-diagnostics-are-document-values-drawn-as-underlines.md)).
  *New in 1.1.0*: completion opens on Ctrl+Space (Ctrl+I also works in ordinary mode, D104) with the words of
  the open documents, and with the server running also as you type one of its trigger characters, with the
  server's candidates first; `K` or the F1 operation "Show information" shows hover information in a tip, and
  `gd` / F12 go to the definition ([ADR 0190](docs/adr/0190-language-server-completion-hover-and-definition-share-one-request-table.md)).
  In Vim INSERT mode Ctrl-n / Ctrl-p complete from the words of the open documents and the server, with Ctrl-e to
  cancel and Ctrl-y to accept; Ctrl+P is the completion key only while the list is shown
  ([ADR 0169](docs/adr/0169-insert-completion-is-a-per-document-word-table-shown-in-the-palette-face.md)).
  *New in 1.1.0*, the editor follows the protocol more closely: documents are opened with the protocol's
  language names (`csharp`, `powershell`, `shellscript` and so on), changes are sent in the form the server asks
  for, a server that asks for saves is told after each save so its diagnostics update, and diagnostics are
  matched to the file even when the drive letter or the percent-encoding of the URI differs. A command whose
  executable is missing or not written as an absolute path, or a `.cmd` / `.bat` (write `node.exe` and the script
  instead), is reported in one line and not started. In `settings.v9`, a `lsp.<name>.command` line for a language
  this version does not know is kept when the settings are written back.
  *New in 1.2.0* (also tried with rust-analyzer, gopls and pyright): each language
  keeps its own server, and switching tabs does not stop it; languages written with the same command line
  (C and C++, TypeScript and JavaScript) share one server for the same project root; the project root is found by looking up from the
  document's folder for the server's marker files (such as `.git` or `Cargo.toml`), never above `:set root=`
  when the document is under it. `]d` `[d` and F8 / Shift+F8 jump between diagnostics, `gl` or the F1 operation
  "Show diagnostic" shows the whole message, and `^` in Ctrl+P lists the diagnostics of the open tabs. `grr`,
  Shift+F12 or the F1 operation "List references" asks for the references of the name at the caret and lists up
  to 1,000 of them under `&` in Ctrl+P ([ADR 0191](docs/adr/0191-language-server-references-symbols-signature-help-and-formatting.md)).
  `gO` or the F1 operation "List symbols" lists up to 1,000 functions, types and other symbols of the current
  document under `%` in Ctrl+P. Typing one of the server's signature trigger characters (such as `(` or `,`)
  shows the signature of the call in a tip above the caret line with the current parameter emphasized; the F1
  operation "Show parameter info" asks for it without a key. The F1 operations "Format document" and "Format
  selection" (no key; the caret line when nothing is selected) apply the server's answer as one edit that one
  undo brings back; they are refused in Vim INSERT, and an answer that arrives in the middle of an input is not
  applied. F2, Vim `grn` or the F1 operation "Rename symbol" asks for the new name on the input line and renames
  the name at the caret through the server ([ADR 0194](docs/adr/0194-language-server-rename-and-code-actions-apply-workspace-edits-tab-by-tab.md)):
  the whole answer is checked first and nothing changes if any part of it is refused; each file is changed in
  its tab, a file that was not open is opened in a tab with unsaved changes (●) and is not written to disk, and
  an answer that spans more than 32 files, creates, renames or deletes files, or reaches a file the server has not
  opened that is not UTF-8 without a BOM (or is over 4 MiB) is refused in one line. Known limits: a server that has not read the other files
  of the project yet may rename the name only in the open files; and if a tab that the server has not opened
  has unsaved changes, the whole rename is refused (save it and try again). If a file that was open
  in a tab is closed, reopened or saved under another name while the answer is on its way, an answer that
  reaches that file is refused as out of date (ask again).
  *New in 1.3.0*: quick fixes. Ctrl+. or the F1 operation "Quick fix" (Vim NORMAL `gra`; not in VISUAL) asks the server for the
  code actions (fixes and refactorings) at the caret or the selection and lists their titles in Ctrl+P; choosing one applies its edit
  the same checked, tab-by-tab way as rename, and an answer that no longer matches the text is not applied
  ([ADR 0194](docs/adr/0194-language-server-rename-and-code-actions-apply-workspace-edits-tab-by-tab.md)).
  In Vim INSERT mode, typing a trigger character also opens the completion list (decision D109). *New in 1.2.0*: while that
  list is open in Vim INSERT mode, ↑ ↓ PageUp PageDown choose a row instead of moving the caret (decision D111). In a list
  opened by a trigger character (ordinary and Vim modes), clicking a row accepts it, Tab accepts the chosen row
  or the top one, and Enter accepts only a row chosen with the arrow keys or Ctrl-n / Ctrl-p.
  *New in 1.4.0*: ghost text (#2137, on by default, ADR 0200 stage 1): while the completion list is open, the
  part of the completion that Tab would put in is shown faintly at the line end (not in the middle of a line,
  giant lines, the grid display or Vim's own Ctrl-n completion); turn it off with `:set noghosttext`, the
  settings drawer or `features=no_ghosttext`.
  *New in 1.4.0*: the list also opens when you start typing a name (#2257, ADR 0200 stage 2): at the first
  character of a word, outside comments and strings, one request per word (`triggerKind` Invoked) and then the
  list narrows as you type; it is the same list as the trigger one (nothing chosen, Tab takes the top row) and
  stays hidden for no suggestions or only the typed spelling. Basic mode has it on (`:set noquicksuggest`,
  the settings drawer or `features=no_quicksuggest`), Vim INSERT has it off (`:set quicksuggestvim` or
  `features=quicksuggestvim`; typed keys only, never for `.`, replays, `:normal!` or IME commits).
  *New in 1.5.0*: fuzzy narrowing (#2328, ADR 0200): suggestions that start with what you typed stay on top in
  their order, followed by those in which the typed letters appear in order (`gUN` finds `getUserName`), best
  match first; the first letter matches only at a word start, a capital or after `_`. Vim's own Ctrl-n list stays prefix-only.
  *New in 1.5.0*: the completion list shows each suggestion's kind as a short word in the theme's syntax colour
  (`fn` `type` `var` `const` `mod` `key` `snip` `word`, the same in every language), the typed letters in bold
  accent, and the chosen suggestion's signature and description in a box to the right of the list (under it when
  the right has no room; text only, cut at the list's height) (#2337, D176).
  *New in 1.4.0*: completion snippets (#2258, on by default, ADR 0200
  stage 3): a snippet from the language server is inserted with its fields; the first field is selected, Tab and
  Shift+Tab move between the fields, and the last field, Esc or a caret outside the fields ends it. Vim INSERT mode
  stays in INSERT and the first character typed in an untouched field replaces its default text; while a macro is
  recorded the plain text is inserted as before. Turn it off with `:set nosnippets`, the settings drawer or
  `features=no_snippets`. *New in 1.4.0*: your own snippets (#2264, ADR 0205): put VS Code style snippet files
  (`<language>.json` or `*.code-snippets`, JSONC) in `%LOCALAPPDATA%\NeNeNib\snippets` (F1 "Open Snippets
  Folder" makes and opens it); they are read once in the background right after the first frame at startup
  (#2273; with both switches off, when the completion list is first opened or a switch is turned on) or with
  F1 "Reload Snippets" (no file watching), listed with the mark `s` in a hand-opened list after the language server's
  suggestions, and expanded with Tab after an exact prefix (`snippettab`, on by default; Vim INSERT mode
  `snippettabvim`, off by default; not while a macro records).
  *New in 1.4.0*: completion auto import (#2266, on by default, ADR 0200 stage 3): the
  `additionalTextEdits` of a completion (an import at the top of the file, the receiver removed by a postfix
  completion such as rust-analyzer's `x.if`) are applied with the accepted text as one undo unit (whether
  imports are added depends on the server: gopls does; *new in 1.5.0* (#2270), rust-analyzer and the TypeScript server do for the
  accepts below, which ask the server with `completionItem/resolve` and wait up to 150 ms, inserting the
  accepted text only when the answer is late, in Vim INSERT too; a fully typed name does not ask yet); an answer
  against the LSP rules (overlapping or outside the document) inserts the accepted text only. A fully typed name still
  applies them on Enter or Tab. Vim INSERT applies them on Ctrl-y, a click, and Tab or Enter in a list that
  opened as you typed; not on Tab or Enter in a list started with Ctrl-n, the implicit commit of Ctrl-n, a
  block-selection INSERT, replays or `.`, and the Ctrl-n list leaves out completions that delete text. Turn it
  off with `:set noautoimport`, the settings drawer or `features=no_autoimport` (completions with extra edits
  are then left out of the list). The settings
  drawer's language-server section lists the servers found on the PC and writes the command line when one is
  chosen. `:LspLog` or the F1 operation "Open Language Server Log" opens the servers' error output and messages
  in an untitled tab, and the status bar shows a server's progress next to the diagnostics count. The editor
  now tells servers that it takes diagnostics and save notices, which typescript-language-server needs before it
  sends diagnostics. A diagnostic message under the caret is now written after the Basic | Vim switch and the
  mode label instead of replacing them, so the switch stays visible and clickable (decision D119).
  *New in 1.4.0*: the language-server section also lists PowerShell, found as PowerShell 7 (`pwsh.exe`) and the newest
  PowerShell extension under `%USERPROFILE%\.vscode\extensions` (PowerShell Editor Services, started with its session file sent to `NUL`);
  known issue: PowerShell Editor Services itself leaves a small log file in `%TEMP%\PowerShellEditorServices\` on each start, which Nib does not choose.
- **FR-022 file explorer** — Ctrl+Shift+E or `:set explorer` / `:set noexplorer` show a folder tree left of the
  body; `:set root=<path>`, `:set root=.`, Ctrl+Shift+R or F1 choose its root, and both are saved in the settings. Keys and the
  mouse work: `j` `k` and the arrows, `gg` `G` / Home End, PageUp PageDown, and `/` `?` with `n` `N` to find a name among
  the visible rows (case ignored, collapsed folders are not searched, D130 · #2119); a single click opens a file or opens / closes a folder (D80), double-click or Enter also moves the focus to
  the body, and dragging the boundary changes the width, which is remembered (D78)
  ([ADR 0162](docs/adr/0162-file-explorer-is-a-side-panel-fed-by-the-folder-port.md)).
  The panel joins the tab band, uses the UI font and marks files with a dot in their syntax color (D81). A tab
  opened by a single click is a preview tab with an italic title, and the next single click replaces it; editing,
  saving, double-click or Enter keeps it (D83). The root folder dialog also lists installed WSL distributions as
  `\\wsl.localhost\<distro>` places. *New in 1.4.0*: file operations in the tree (#1014,
  [ADR 0204](docs/adr/0204-explorer-file-operations-go-through-one-entry-port-and-the-input-line.md)): `a` / `A` create a
  file / folder (a new file opens at once), `r` or F2 renames (open tabs follow the new path), and `d` or Delete
  moves the row to the Recycle Bin after a y/n question on the input line. Saved tabs of a recycled file close,
  unsaved ones stay; places without a Recycle Bin are never deleted permanently. The same five operations are in
  the F1 list and in the tree's right-click menu (also the Menu key and Shift+F10 while the tree has the focus).
  *New in 1.4.0*: the tree reads the open folders again after saving a new file into one, when the window comes back to
  the front, and on `R` or the F1 operation "Refresh Explorer" (#2226); open folders, the selected row and the scroll
  position stay.
- **FR-023 – FR-027 editing features** — matchparen (FR-024) is done and on by default. *New in 1.4.0*: line comment
  toggling (FR-024, #2150): Ctrl+/ in ordinary mode (also "Toggle Line Comment" in F1) and Vim `gc{motion}`, `gcc` and
  VISUAL `gc` comment out the caret line or the selected lines, or uncomment them when all are comments. The mark
  comes from the document's language (`//` `#` `--` and the like; `<!-- -->` for HTML, XML and Markdown, `/* */` for
  CSS), one space follows it and it goes at the shallowest indent; blank lines are skipped, and a language with no
  mark gets a one-line notice in ordinary mode. One Ctrl+Z (or `u`) undoes it. *New in 1.1.0*:
  easymotion (FR-023, under FR-003 above) and project-wide search (FR-026): Ctrl+Shift+F in either mode, the F1
  operation "Search in project" or Vim `:grep {text}` opens Ctrl+P with `!`, and every change of the text
  searches again on the background worker, under the explorer root or else the active document's folder.
  The text matches literally, ignoring case (as Ctrl+F with `ignorecase`), or as a Vim pattern after a
  leading `/`; one hit per line, up to 1,000 hits, and Enter opens the file at the hit's line and column.
  Hidden folders, `.git` `node_modules` `build` `out`, junctions and symbolic links to folders, files over
  16 MiB and files with a NUL in their first 8 KiB are skipped, and lines that are not valid UTF-8 (such as
  Shift_JIS files) are not matched
  ([ADR 0167](docs/adr/0167-project-search-runs-on-the-worker-and-streams-hits-into-the-palette.md)).
  *New in 1.2.0*: indent guides (FR-025, off by default,
  [ADR 0193](docs/adr/0193-body-decorations-are-column-spans-drawn-over-the-retained-layout.md)):
  `:set indentguides` or the settings drawer draws a vertical line at each indent level. The level width is
  guessed from the opened document, or else taken from `:set indentguidewidth=` (2, 4 or 8; 4 by default).
  The lines are rainbow colored by level (`:set indentguidestyle=rainbow|plain`, `indentguidecolorcount=` 3–6
  and 4 by default, fewer when the theme has fewer distinct colors), and the level around the caret is drawn
  stronger (`:set indentguidehighlightcurrent`, on by default). A wrapped line shows them on its first screen
  row only; both split panes show them (the stronger level only in the active pane), and the preview, a line
  being composed with the IME, giant lines and the grid display do not.
  *New in 1.3.0*: invisible characters (#1977, off by default, ADR 0193 stage 2): `:set list` or the settings
  drawer shows line breaks (`↵`, with a small `←` before it on a CRLF line), Tabs (`→` across the Tab),
  ideographic spaces (a square outline) and spaces (`·`) as marks drawn over the text, so columns, the
  caret and wrapping do not move. Each kind has its own switch (`:set listeol`, `listtab`,
  `listwidespace`, on by default) and spaces show at the line end only (`:set listspace=trail`, the
  default, drawn stronger), everywhere (`all`) or not at all (`none`). `listchars` is not supported.
  Both split panes show them; the preview, a line being composed with the IME, giant lines and the grid
  display do not, and the Vim mode's hidden final line break has no mark.
  *New in 1.3.0*: bracket colors (#2093, off by default, ADR 0193 stage 3): `:set bracketcolors` or the
  settings drawer colors `( ) [ ] { }` by nesting depth in the indent guides' rainbow colors; brackets in
  strings and comments are not counted (as matchparen), a bracket opened more than 200 lines above the
  first visible line is not seen, and the preview, a line being composed with the IME, giant lines and
  the grid display are not colored. Bracket pair guides are planned (#1976).
  Planned: the rest of commentary (`gcgc`, `gcu`, the `gc` text object), surround and autopairs (FR-024), changed-line markers
  and a yank flash (FR-025), replacing in search results and `.gitignore` (FR-026) and the rest of the `:s`
  family (FR-027: the typing preview and the other `:g` `:v` commands; `:s` itself is under FR-003,
  and the `c` flag, `:d` `:y` and `:g` `:v` with `d` and `s` are *new in 1.1.0*).
- **FR-029 display language** — the screen text is shown in Japanese, English or Simplified Chinese
  (Korean, Spanish and German come in a later version, decision D100, and show English until then). The default follows the Windows
  display language; `:set language=ja`, `en`, `zh-hans` or `system` (also from Ctrl+P `:`, or the F1
  operation "Choose Display Language" / 「表示言語を選ぶ」) switches at once and is saved in `settings.v9`;
  `:set language?` shows the choice and what it resolved to. Vim messages, mode names, key names and theme
  names stay as they are. Every screen string comes from one table per language, and string literals with
  Japanese or Chinese text outside those tables fail the conformance check CNF-016
  ([ADR 0123](docs/adr/0123-ui-language-is-a-versioned-setting.md)). The Chinese text is a machine
  translation; corrections are welcome ([docs/i18n/REVIEW.md](docs/i18n/REVIEW.md)).
- **FR-028 / FR-030** — *New in 1.1.0*: Ctrl+, opens the settings drawer at the right (D102): a search box, six sections, switches
  and choices that apply at once, the estimated cost of one keystroke for the features that are on, and three
  presets; closing it saves ([look](docs/design/2026-11-18-settings-modal-look.md),
  [ADR 0170](docs/adr/0170-settings-modal-lists-features-with-measured-speed-cost-tiers.md)). *New in 1.2.0*:
  a choice row (such as the theme or the display language) opens a list on a click on its value, Enter,
  Space (with the search box empty), Alt+↓ or F4, while ← → still step through the values without opening
  it; the list shows up to 10 rows with ✓ on the current value, moves with ↑ ↓ Home End PgUp PgDn and by
  first letters, and closes with Esc, Alt+↑ or F4 (Tab chooses and closes); the value applies when chosen.
  The focused row of the drawer and the chosen row of the completion list are outlined with a 1 DIP frame in
  the text color, checked to stand out in all 125 themes
  ([look](docs/design/2026-11-24-settings-select-and-focus.md)). *New in 1.5.0*: a longer description of the focused
  row, up to three lines, shows below the list (not in a short window) (#2523). A first
  minimap (a retained bitmap at the right edge, `:set minimap`, off by default) shows the document with its
  visible range shaded and edged in the accent color; a click on it scrolls that line to the middle of the
  screen and a drag follows the pointer, without moving the caret
  ([ADR 0171](docs/adr/0171-minimap-is-a-retained-bitmap-redrawn-only-for-edited-lines.md)). A start without
  files or previous tabs shows a start screen on the empty untitled document (decision D70,
  [ADR 0172](docs/adr/0172-start-screen-shows-recent-files-and-entry-actions-on-the-untouched-untitled-document.md)):
  the title, up to 10 recent files and 10 bookmarks as name and folder (read after the first frame, and read
  again in the background whenever the screen appears, so a new untitled tab from Ctrl+T shows them too),
  新しいファイル (with its key Ctrl+T) / ファイルを開く / フォルダを開く (with its key Ctrl+Shift+R, decision D85)
  and the main shortcuts in one column centred horizontally and vertically. ↑ ↓ (and `j` `k` in Vim NORMAL)
  select a row, Enter or a click runs it, and typing or opening a document hides the screen.
- **FR-031 Notepad's operations** — in ordinary mode Ctrl+F finds, F3 / Shift+F3 move to the next or previous
  match, Ctrl+H replaces (Enter one, Ctrl+Enter all) and Ctrl+G goes to a line; Vim mode keeps its own keys and
  reaches the same features from F1 through its `/` and `:` lines
  ([ADR 0174](docs/adr/0174-ordinary-mode-find-replace-and-go-to-line-share-the-input-line-and-the-vim-matcher.md)).
  Printing from F1 or `:hardcopy` draws the body layout
  ([ADR 0177](docs/adr/0177-printing-is-one-port-that-draws-the-body-layout-into-an-xps-print-control.md)).
  F5 inserts the date and time. *New in 1.4.0*: in HTML, XML, PHP and Markdown documents, **Expand Emmet
  Abbreviation** in the F1 list expands the Emmet abbreviation left of the caret (`ul>li.item*3`, `a`, `!` and
  so on, including every upstream HTML snippet name) with the same output as upstream Emmet 2.4.11, in one
  undo step ([ADR 0201](docs/adr/0201-emmet-abbreviation-expands-through-one-pure-function.md); no key in 1.4.0;
  the limits, such as the nine `…:d` snippets with `[disabled.]` that are refused, are in ADR 0201).
  *New in 1.5.0*: when the expansion has two or more places to stop, `Tab` and `Shift+Tab` walk them through the
  same snippet walk as completion, ending at the last place as VS Code does (#2321). In Vim mode's INSERT,
  `Ctrl+Y ,` expands it too (emmet-vim's key, in HTML, XML and PHP; a user's `imap <C-y>…` wins, and `,` is
  typed when there is nothing to expand or while recording a macro); with **Use Windows keys**, where `Ctrl+Y`
  redoes, INSERT's `Ctrl+E` expands instead (#2507). In Basic mode, `Tab` after an abbreviation
  (where VS Code's Emmet expands on Tab) and `Ctrl+E` expand it in HTML, XML and PHP; a completion list and your
  own snippet's prefix come first, and `emmet`, `emmettab`, `emmetmarkdown`, `emmetstrict` (a stricter Tab) and
  `emmetfirst` (an abbreviation with symbols before the completion list) in `features=` choose (#2366).
  *New in 1.5.0*: numbering modifiers `$@-` (backwards), `$@N` (from N) and `$@-N` give upstream's numbers
  (`li.item$@-*3` → `item3` `item2` `item1`, #2426).
  *New in 1.5.0*: Vue and Svelte files expand with keys too (HTML form; `Tab` not inside `<script>` or `<style>`;
  `emmetvue` `emmetsvelte`, on by default), and with `emmetjsx` (off by default) `.jsx` and `.tsx` files expand in
  upstream's JSX form (`className`, `htmlFor`, `<br />`, `styleName={styles.a}`); there `Tab` expands where VS Code
  does, in JavaScript code too (`const x = foo` → `<foo></foo>`; `emmetstrict` keeps it to line starts and after `>`,
  #2446). In Svelte, `Tab` leaves `{count}` alone. Attribute values written `{expr}` now come out in braces in every
  form, as upstream does (`a[href={url}]` → `<a href={url}></a>`; 1.4.0 wrote `href="{url}"`).
  *New in 1.5.0*: **Wrap with Emmet** in the F1 list asks for an abbreviation and wraps the selection (or, with none, the
  current line, #2509) in its tags in
  one undo step (`ul>li*` makes one `<li>` per line, `$#` is the wrapped text, and `a` around a URL or an email
  address fills in `href`), from Basic mode and from Vim mode except a block selection (#2473).
  *New in 1.5.0*: in Basic mode and Vim's INSERT, in HTML, XML and the HTML parts of PHP, typing `>` at the end of
  an opening tag adds its closing tag after the caret, and `</` fills in the name of the nearest open tag; one
  `Ctrl+Z` (or `u`) takes back only the added text, `.` and macros repeat it as typed text, and `closetag` in
  `features=` turns it off (#2419, #2429,
  [ADR 0209](docs/adr/0209-closing-tags-are-decided-by-one-pure-function-and-recorded-as-inserted-text.md)).
  *New in 1.4.0*: **Indent with Spaces** and **Indent with Tabs** in the F1 list change the leading indentation
  of the selected lines (or the whole document) in one undo step, in both modes; both count levels (one Tab,
  or `shiftwidth` spaces), so the columns move when `shiftwidth` and `tabstop` differ (#2231,
  [ADR 0196](docs/adr/0196-vim-indent-shiftwidth-expandtab-shiftround-from-the-window.md); no key yet).
  *New in 1.4.0*: in ordinary mode `Tab`, `Shift+Tab` and `Backspace` indent as VS Code does: with `expandtab`
  `Tab` types spaces to the next `shiftwidth` stop and `Backspace` in the leading indentation goes back one stop;
  `Tab` on a selection over several lines (or a whole line) and `Shift+Tab` move the lines one level, in one undo
  step. With the default (Tabs) `Tab` and `Backspace` without a selection are unchanged (#2250, ADR 0196).
  Ctrl + wheel, the encoding choice and the full Markdown preview are listed
  above. Ordinary mode also takes Ctrl+N (new tab), Ctrl+Insert / Shift+Insert / Shift+Delete (copy / paste /
  cut) and Ctrl+Shift+Z (redo). *New in 1.1.0*: a right-click in the text, Shift+F10 or the menu key opens a
  menu with Cut, Copy, Paste, Delete, Select all, Find and Replace (decision D97); in ordinary mode it runs the
  usual operations, and in Vim NORMAL and VISUAL it runs Vim's keys for them (`"+y` `"+d` `"+p` and so on).
- **FR-032 Vim `map`** — `:map`, `:nmap`, `:imap`, `:vmap`, `:xmap`, `:omap`, the `noremap` and `unmap` forms and
  `:let mapleader=` are stored as `map.<mode>.<lhs>=` and `mapleader` lines in `settings.v9` and applied at the
  window entry, in Vim mode only
  ([ADR 0176](docs/adr/0176-vim-map-is-a-settings-row-applied-by-one-key-table-at-the-window-entry.md)).
- **Hand-written customizations (`.nibrc`)** — *New in 1.5.0*: `%USERPROFILE%\.nibrc` (else
  `%USERPROFILE%\.config\nib\nibrc`) holds the same `set`, `colorscheme`, `map` and `let mapleader` lines you
  type after `:`. It is read once at start, after the first frame and before any key, layered over
  `settings.v9` without writing either file; lines with mistakes are skipped with one status line naming the
  first of them. Saving it inside NeNe Nib applies it at once and updates `settings.v9`; a file with mistakes is
  not saved, and the caret moves to the first one. Changing a setting with `:set`, `:map` or the Settings panel
  rewrites the value on its line, if there is one ([ADR 0206](docs/adr/0206-nibrc-is-read-after-the-first-frame-and-checked-by-the-ex-evaluator.md)).
- **FR-033 Windows right-click registration** — the F1 operation "Add to Windows Right-Click Menu"
  (「Windows の右クリックに登録する」) adds NeNe Nib to the File Explorer right-click menu and "Open with" under
  `HKCU` without administrator rights; "Remove from Windows Right-Click Menu" (「登録を外す」) removes it. The
  names are written in the display language of the moment you register. Nothing is written at startup. This is
  ZIP version only: in the Microsoft Store (MSIX) version the entry does not appear in File Explorer (checked on a
  real machine for 1.0.0; most likely because Windows keeps the write inside the package), so from 1.1.0 the two
  operations are left out of the F1 list there and say so in one line if reached another way. The Windows 11
  top-level menu waits for a signed, packaged release
  ([ADR 0178](docs/adr/0178-shell-registration-is-one-port-written-only-by-an-explicit-operation-under-hkcu.md)).
- **FR-034 Markdown task lists** — the preview draws `- [ ]` / `- [x]` checkboxes; clicking one writes the change
  into the text as one undo step, in the side pane and in the full view.

## Using the settings commands

In Vim NORMAL, press `:` and enter `colorscheme` to see the current theme, `colorscheme dracula`
to switch, or `colorscheme system` to follow Windows. `Tab` / `Shift+Tab` cycle completions (*new in 1.5.0*: also
the names of commands that work without an argument, such as `tabedit`, `split` and `registers`, #2221).
Use `set fontsize=18` or `set guifont=Cascadia Code:h18` for the body font. `Enter` applies;
`Esc` cancels. Left/Right, Home/End, Backspace/Delete and single-line `Ctrl+V` edit the command.
Press `Ctrl+P` in either editing mode and type `:` to choose the same commands from a filtered list,
together with `set wrap` / `nowrap`, `set guide` / `noguide`, `set hlsearch` / `incsearch` and their `no`
forms, `set ignorecase` / `smartcase` / `relativenumber` / `scrolloff=` / `autoindent` (`ai`; *new in 1.1.0*), `set display=grid|text`,
`set finderpreview=auto|right|below|off` (`fpv`; *new in 1.1.0*; the Ctrl+P preview pane, also cycled by `Ctrl+Shift+P` while the list is open),
`set filetype=`, `syntax on|off`, `set clipboard=unnamed`, `set explorer` / `root=`, `set lsp`, `set language=`,
`preview full|side|off`, `hardcopy`, `only` and the tab commands.
Use `set noguide` to hide shortcut hints and `set guide` to show them again (the default).

Settings are saved in `settings.v9` (*new in 1.5.0*: the keys of `settings.v8` and `tabstop` (8 unless changed) and
`vim_keys` (`ask` until the question about the nine overlapping Vim keys is answered, then `vim` or `windows`; ADR 0210)); if it is
absent it reads `settings.v8` (the file 1.4.0 reads and writes, with the Vim keys `shiftwidth`, `expandtab`, `shiftround`,
`softtabstop`, `smartindent`, `whichwrap` and `clipboard`; the new keys start at `tabstop=8` and `vim_keys=ask`) and leaves
it as it is; a settings change made in 1.4.0 after `settings.v9` exists goes to `settings.v8` and is not seen by 1.5.0,
and the other way round. If `settings.v9` and `settings.v8` are absent, it reads `settings.v7` (the file
1.3.0 reads and writes, with the invisible character kinds `list_eol`, `list_tab`, `list_wide_space` and `list_space`; the v8 keys
start at `shiftwidth=8`, `noexpandtab`, `noshiftround`, `softtabstop=0`, `nosmartindent`, `whichwrap=b,s` and `clipboard=unnamed` (on)). If
`settings.v9`, `settings.v8` and `settings.v7` are absent, the editor reads `settings.v6` (the file 1.2.0 reads and writes; the invisible character kinds start on, on, on and `trail`), and if that is absent too, `settings.v5` (the file 1.1.0 reads and writes; `caret_motion` starts off, `caret_motion_time` starts at 120 ms, `caret_sparks` starts off, `pane_resize_step` starts at 5 and `pane_resize_step_vim` starts off), then `settings.v4` (the file 1.0.0 reads and writes; `autoindent` starts off and `finder_preview` starts `auto`), then `settings.v3`, then `settings.v2`, then `settings.v1`
only when v2 is also absent; older versions enable wrapping. The first actual settings change writes the new file; the older files are left intact for older
versions. A settings change made in 1.0.0 after `settings.v5` exists goes to `settings.v4` and is not seen by later versions, and the other way round (ADR 0170); in the same way, a change made in 1.1.0 after `settings.v6` exists goes to `settings.v5` and is not seen by later versions, and the other way round (ADR 0192), a change made in 1.2.0 after `settings.v7` exists goes to `settings.v6` (ADR 0193), a change made in 1.3.0 after `settings.v8` exists goes to `settings.v7`, and a change made in 1.4.0 after `settings.v9` exists goes to `settings.v8`. A broken new file is reported and blocks settings writes until repaired and restarted.

The settings file format and failure behavior are specified in
[ADR 0020](docs/adr/0020-versioned-editor-settings-and-point-font-size.md) and the migration in
[ADR 0079](docs/adr/0079-operation-guides-and-settings-migration.md); command behavior is in
[ADR 0022](docs/adr/0022-ex-command-line-and-settings-evaluation.md) and
[ADR 0023](docs/adr/0023-command-palette-and-shared-input-session.md).
Put a [user-theme file](docs/design/user-theme-format.md) in the themes folder, restart, then choose it through
the same `colorscheme` command or Ctrl+P list. Invalid themes report their name and reason; a missing or broken
saved theme leaves the original settings intact and blocks settings writes until repaired and restarted. See
[ADR 0025](docs/adr/0025-user-theme-catalog-and-selection.md).

## What it will be

- One `.exe`, starts instantly, draws with the GPU (Direct2D / DirectWrite, DXGI flip model, DirectComposition).
- Ordinary editing like Notepad, or Vim editing (vanilla Vim defaults first), switched by one key.
  The Vim engine is written from scratch and verified against a real headless Vim.
- Tabs in the title bar, `Ctrl+P` for open files, bookmarks, history and the current folder, a Markdown preview,
  a side file explorer and an optional language server.
- UTF-8 by default with Shift_JIS detection, 1 GB files read on a background worker, Japanese IME from day one.

The requirements are in [SPECIFICATION.md](SPECIFICATION.md) (Japanese).

## How it is built

This repository follows the AYANE strict policy: **one meaning, one canonical implementation path, enforced by machines.**

- `docs/ARCHITECTURE_CONSTITUTION.md` — the rules (ARC-NNN) and how far C++23 / clang-cl reaches for each of them
- `docs/CODING_RULES.md` — the approved subset of C++ (CPP-NNN)
- `docs/QUALITY_GATES.md` — what is enforced right now (active / planned / impossible), the only source of truth
- `docs/quality/phase0-results.json` — the 114 compiler, linker and tool measurements the rules are based on
- `docs/adr/` — decisions: clang-cl over cl, Direct2D over GDI, one UI thread plus one worker, an own Vim engine, a speed gate

Select the smallest checks for the changed behavior and its direct dependencies/callers, and record
the regression rationale and results in the PR. Reuse successful results when the relevant inputs
are unchanged. CI runs only immediately before merging non-document changes through `eng/merge-pr.py`:
a `check` job runs conformance and validates Git conventions and verification records, and a `build-and-test`
job checks formatting, builds every Release target, checks linker symbols and runs CTest. Reviewed pull
requests can be stacked on one integration branch and merged after a single CI run (`merge-pr.py --integration`).
Documentation-only changes skip CI; their PR records a clean `python eng/conformance.py` run.
See `docs/QUALITY_GATES.md`.

For a new Vim fixture group, regenerate just that group with
`python eng/vim-oracle.py --regenerate --only <name-prefix> --reuse-ref <commit>`.
The generator validates the previous inputs, measurement code and Vim environment before reusing
unchanged expectation rows. See [ADR 0026](docs/adr/0026-vim-character-search-and-scoped-oracle.md).
Write one fixture per line; `python eng/vim-oracle.py --format` stores `tests/vim/fixtures.json` in
its one canonical form without running Vim, and CNF-011 refuses any other spelling.

Full verification is opt-in and requires a concrete reason why narrower checks cannot cover the change:

```powershell
pwsh -NoProfile -File ./eng/check.ps1 -Full -Reason 'Concrete scope and reason'
```

It needs Visual Studio Build Tools with the pinned MSVC toolset and the bundled LLVM 19.1.5, CMake, Ninja and
Python 3.12 (`eng/tool-versions.json`). Run `pwsh -NoProfile -File ./eng/bootstrap.ps1` once after cloning.
The Phase 0 measurements can be reproduced with `pwsh -NoProfile -File ./eng/measure-language.ps1`.

## Privacy

NeNe Nib collects and sends no personal information and makes no network connections of its own; see
[PRIVACY.md](PRIVACY.md) (English and Japanese).

## License

MIT. See [LICENSE](LICENSE). The typewriter sounds in `src/adapters/win32/sounds` and the script that makes
them are part of the project and under the same license; no outside sound material is used.
