# Vim editing

Press `Ctrl+Shift+Space` to switch NeNe Nib to Vim mode, where you write with the same keys as Vim. The first half of this chapter covers the first things to learn if you have never used Vim. The second half is for people who know Vim, and lists in tables the keys and commands you can use in Nib.

> Right after you switch to Vim mode, you are in NORMAL, and the characters you type do not go into the text. Press `i` to enter INSERT, and then what you type is inserted. To go back to Basic mode, press `Ctrl+Shift+Space` again.

## First steps for people new to Vim

### How the modes work

In Vim, the same key does different things depending on the current state. Vim calls these states "modes". To keep them apart from Nib's Basic mode and Vim mode, this chapter writes them as NORMAL, INSERT, and VISUAL, the way they appear on the screen.

The status bar and the shape of the caret change with the state.

| State | What it is for | Status bar shows | Caret shape |
|---|---|---|---|
| NORMAL | You move with keys and give commands such as delete and copy. The characters you type do not go into the text. | `NORMAL` | A block that covers a character |
| INSERT | The characters you type go into the text. You can write just as in Notepad. | `INSERT` | A vertical line |
| VISUAL | You select a range. You can give commands to the selected range. | `VISUAL`, `VISUAL LINE`, `VISUAL BLOCK` | — |

The current state appears to the right of **Basic | Vim** on the left side of the status bar. If you are unsure, look here first.

<!-- Screenshot: NORMAL and INSERT shown on the left side of the status bar (to be added) -->

- When you switch to Vim mode, you always start in NORMAL.
- From any state, press `Esc` to go back to NORMAL.
- The input method (IME) turns off automatically in NORMAL, and turns back on when you enter INSERT.

### Start writing and return to NORMAL

Press one of the following keys in NORMAL to enter INSERT, where you can type text. When you finish writing, press `Esc` to go back to NORMAL.

| To do this | Do this | What happens |
|---|---|---|
| Write before the caret | `i` | Enters INSERT before the character at the caret. |
| Write after the caret | `a` | Enters INSERT after the character at the caret. |
| Make a new line below and write | `o` | Makes an empty line below the current line and enters INSERT there. |
| Make a new line above and write | `O` | Makes an empty line above the current line and enters INSERT there. |
| Write from the start or end of the line | `I` / `A` | Enters INSERT before the first character of the line, or at the end of the line. |
| Go back to NORMAL | `Esc` | Stops writing and goes back to NORMAL. |

### Move the caret

In NORMAL, you move the caret with letter keys. The arrow keys, `Home`, `End`, `PgUp`, and `PgDn` also work.

| To do this | Do this | What happens |
|---|---|---|
| Move left, down, up, or right by one | `h` / `j` / `k` / `l` | Moves one character left, one line down, one line up, or one character right. |
| Move to the next or previous word | `w` / `b` | Moves to the start of the next word or the start of the previous word. |
| Move to the start or end of the line | `0` / `$` | Moves to the first or last character of the line. |
| Move to the first or last line of the document | `gg` / `G` | Moves to the first line or the last line of the document. |
| Move to a specific line | Type `:120` and press `Enter` | Moves to line 120. |

If you type a number before a key, the key is repeated that many times. For example, `5j` moves down five lines.

### Delete, copy, paste, and undo

| To do this | Do this | What happens |
|---|---|---|
| Delete one character | `x` | Deletes the character at the caret. |
| Delete one line | `dd` | Deletes the current line. You can paste the deleted line. |
| Copy one line | `yy` | Copies the current line. |
| Paste | `p` / `P` | Pastes the text you copied or deleted after the caret (below, for lines) or before the caret (above, for lines). |
| Undo | `u` | Undoes the last edit. |
| Redo | `Ctrl+R` | Redoes the edit you undid. |
| Repeat the same edit | `.` | Repeats the last edit at the caret. |

In Vim mode, **Copy** and **Paste** in the right-click menu still use the Windows clipboard, so you can exchange text with other apps. (Internally, they run Vim keys such as `"+y` and `"+p`.)

*new in 1.4.0* Text you delete with `dd`, `x` or `c` or copy with `yy`, without naming a register, also goes into the Windows clipboard, and `p` without a register pastes the clipboard (Vim's `clipboard=unnamed`, on by default). Text also goes into a place used only inside Nib (Vim calls it a register). Type `:set clipboard=` to stop sharing the clipboard (saved), or turn off **Use Windows Clipboard for Vim Copy and Paste** in **Settings**.

### Select a range

| To do this | Do this | What happens |
|---|---|---|
| Select a range of characters | Press `v`, then move | Enters VISUAL and selects as far as you move. |
| Select whole lines | Press `V`, then move | Enters VISUAL LINE and selects whole lines. |
| Delete or copy the selected range | `d` / `y` | Deletes or copies the selected range and goes back to NORMAL. |
| Stop selecting | `Esc` | Clears the selection and goes back to NORMAL. |

If you select a word with a double-click or a line with a triple-click, you enter VISUAL. *new in 1.5.0* You can also select by dragging the mouse. A drag enters VISUAL from the character you pressed; dragging with `Alt` held makes a block VISUAL, and a drag after a double-click or a triple-click grows by whole words or whole lines. `Shift`+click selects from the caret to the clicked character (in VISUAL, only the caret end moves). If you drag while in INSERT, you return to INSERT after acting on the selection (for example, deleting it). A plain click while in VISUAL ends VISUAL and moves there (back in INSERT if the selection came from a drag in INSERT). A press that only moves a little is still a plain click.

### Save and close

In NORMAL, type `:` to show a line at the bottom of the screen where you type commands. Type a command and press `Enter` to run it.

| To do this | Do this | What happens |
|---|---|---|
| Save | `:w` | Saves changes to the current file. You can also save with `Ctrl+S`. |
| Save and close the tab | `:wq` | Saves, and then closes the current tab. |
| Close the tab | `:q` | Closes the current tab. If there are unsaved changes, the tab does not close. |
| Close the tab without saving | `:q!` | Discards the changes and closes the current tab. |
| Save and close the tab (keys) | `ZZ` | Same as `:x`: saves only if there are changes, and then closes the current tab. *new in 1.4.0* |
| Close the tab without saving (keys) | `ZQ` | Same as `:q!`. *new in 1.4.0* |
| Save only if changed | `:up` | Saves like `:w`, but only when there are changes. *new in 1.4.0* |
| Overwrite even if changed outside | `:w!` `:wq!` `:x!` `:up!` | Saves over the file without asking, even if another app changed it. *new in 1.4.0* |
| Reload from the file | `:e!` | Discards the changes and reads the file again. `u` brings back the text from before the reload. *new in 1.4.0* |
| Check for outside changes | `:checktime` | Checks whether another app changed the open files. *new in 1.5.0* |
| Close every tab | `:qa` | Closes every tab and the window. If any tab has unsaved changes, nothing closes, Nib switches to that tab and shows its name. *new in 1.4.0* *new in 1.5.0* As when you close the window with ×, the tabs come back the next time you start Nib without a file. |
| Close every tab without saving | `:qa!` | Discards the changes and closes every tab and the window. *new in 1.4.0* |
| Save every tab | `:wa` | Saves every named tab with unsaved changes, without switching tabs. A tab that cannot be saved (no name, cannot be written, or changed by another app) is left unsaved, and Nib shows the first one and how many are left. If the current tab was changed by another app, Nib asks first, as with `:w`. *new in 1.5.0* |
| Save every tab and close | `:wqa` `:xa` | Saves like `:wa` and closes the window when every tab is saved (the tabs come back the next time). If any tab is left unsaved, the window stays open. *new in 1.5.0* |
| Cancel the command | `Esc` | Closes the command line. |

### Return to Basic mode

`Esc` does not return you to Basic mode. `Esc` only returns you to NORMAL. To go back to Basic mode, press `Ctrl+Shift+Space` from any state, or click **Basic | Vim** on the left side of the status bar. The text, the undo history, and the caret position stay as they are.

### Keys that differ from Basic mode

Vim mode gives priority to Vim keys, so some keys work differently from Basic mode.

| To do this | Basic mode | Vim mode |
|---|---|---|
| Save | `Ctrl+S` | `Ctrl+S` (the same) or `:w` |
| Undo and redo | `Ctrl+Z` / `Ctrl+Y` | `u` / `Ctrl+R`, *new in 1.5.0* or `Ctrl+Z` / `Ctrl+Shift+Z` (these also work in INSERT and keep you in INSERT; `Ctrl+Y` is the Vim key that scrolls the view) |
| Open a file | `Ctrl+O` | `Ctrl+Shift+O` (`Ctrl+O` is the Vim key that goes back to where you were before) |
| Close a tab | `Ctrl+W` | `Ctrl+F4` or `:q` (`Ctrl+W` is the Vim key for split windows) |
| New tab | `Ctrl+T` / `Ctrl+N` | `Ctrl+T` (in INSERT it is the Vim indent key; `Ctrl+N` is a Vim key) |
| Bookmark | `Ctrl+D` | `Ctrl+Shift+D` |
| Find, replace, and go to a line | `Ctrl+F` / `Ctrl+H` / `Ctrl+G` | `/`, `:s`, `:120`, and so on (`Ctrl+F`, `Ctrl+H`, and `Ctrl+G` keep their Vim functions) |

Commands that have no key are available from **All Commands** (`F1`) in both modes.

### Choose the nine keys that overlap with Windows

*new in 1.5.0* The first time you switch to Vim mode, Nib asks whether nine keys that work differently in Vim and Windows should follow Vim or Windows.

| Key | Vim way | Windows way |
|---|---|---|
| `Ctrl+X` | Decrease a number by 1 | Cut |
| `Ctrl+V` | Start a block selection | Paste (block selection: `Ctrl+Q`) |
| `Ctrl+A` | Increase a number by 1 | Select all |
| `Ctrl+Y` | Scroll up one line | Redo |
| `Ctrl+F` | Scroll down one screen | Find |
| `Ctrl+O` | Go back to the previous place | Open a file |
| `Ctrl+W` | Window commands (split, etc.) | Close the tab |
| `Tab` | Go forward to the next place | Indent (`Shift+Tab` takes it back) |
| Input method (IME) | Turns off by itself in NORMAL | Stays as you left it |

- Choose a button with `Tab` or `←` `→` and press `Enter`, or click it. If you close the question with `Esc` or ×, the keys follow Vim this time, and Nib asks again after the next start.
- To change the answer later, use **Vim Mode Keys** in **Settings** (`Ctrl+,`). **Vim Mode Key List** below it shows the same table.
- The answer works in NORMAL, VISUAL, and INSERT. While Vim waits for the rest of a command (after `f`, `d`, or `3`, for example) and inside the `:` and `/` lines, the keys always follow Vim. `Tab` in INSERT does not change.
- With **Use Windows keys**, the IME stays on in NORMAL and VISUAL. While it is on, the keys you type go to the IME: they do not work as commands, and the text is not entered. When the status bar tells you so, turn off the IME.
- With **Use Windows keys**, these Vim functions are not available on those keys: `Ctrl+O` (one command), `Ctrl+W` (delete a word) and `Ctrl+Y` (accept a completion, copy the character above, Emmet `Ctrl+Y ,`) in INSERT, `Tab` (forward in the jump list) in NORMAL, and the window commands that start with `Ctrl+W`. You can accept a completion with `Enter` or `Tab`, expand an Emmet abbreviation with `Ctrl+E` in INSERT, and use commands such as `:split` and `:only` for the panes.
- `Ctrl+Q` starts a block selection in NORMAL and VISUAL with either answer.

## Reference for Vim users

From here on, this chapter is for people who have used Vim. If you do not know Vim, the first half is enough to use Nib.

Nib's Vim editing is not an embedded copy of Vim; it was built from scratch. It is verified by 8,502 tests (plus 428 for wrapped display) that compare its output with real Vim 9.1 for the same keystrokes.

### Motions

| Category | Keys |
|---|---|
| Characters and lines | `h` `j` `k` `l` `0` `^` `$` `_` `g_` `{N}\|`, `Home` `End` |
| Words | `w` `b` `e` `ge` `W` `B` `E` `gE` |
| To a character in the line | `f` `F` `t` `T` `;` `,` |
| Document and screen | `gg` `G` `{N}%` `H` `M` `L` |
| Matching bracket | `%` |
| Paragraphs and sentences | `{` `}` `(` `)` |
| Wrapped screen lines | `gj` `gk` `g0` `g^` `g$` `gm` `gM` |
| Scrolling | `Ctrl+D` `Ctrl+U` `Ctrl+F` `Ctrl+B` `Ctrl+E` `Ctrl+Y`, `zt` `zz` `zb` `z<CR>` `z.` `z-` `z+` `z^` |
| Horizontal scrolling (when lines are not wrapped) | `zl` `zh` `zL` `zH` `zs` `ze` |

A character written with an accent or similar mark added after it moves as one character, together with its marks.

### Operators and text objects

Operators (commands such as `d` that act on the motion or range that follows) can be combined with motions and text objects (notations such as `iw` that point to a unit such as a word or the inside of brackets). As in Vim, counts are multiplied (`2d3w` deletes six words).

| Category | Keys |
|---|---|
| Operators | `d` `c` `y` `>` `<` `g~` `gu` `gU` |
| Whole lines and to the end of the line | `dd` `cc` `yy` `D` `C` `Y` |
| Single-character edits | `x` `X` `r` `s` `S` `~` |
| Joining lines | `J` `gJ` |
| Pasting | `p` `P` |
| Increasing and decreasing numbers | `Ctrl+A` `Ctrl+X`, `g Ctrl+A` in VISUAL |
| Text objects | `iw` `aw` `iW` `aW`, quotes (`i"`, `a"`, and so on), brackets (`i(`, `a{`, and so on; `b` and `B` also work), `ip` `ap` `is` `as` `it` `at` |
| Entering INSERT | `i` `a` `I` `A` `gI` `o` `O` (a count can be added), `gi` |
| Inside INSERT | `Ctrl+W` `Ctrl+U` `Ctrl+R {register}`, `Ctrl+O` (one NORMAL command), *new in 1.5.0* `Ctrl+G U` (the next `←` or `→`, if it stays within the line, does not break the insert: one `u` takes it all back and `.` repeats it), *new in 1.4.0* one indent level deeper or shallower `Ctrl+T` `Ctrl+D` (`0 Ctrl+D` `^ Ctrl+D`), *new in 1.5.0* expand an Emmet abbreviation `Ctrl+Y ,` (`Ctrl+E` with **Use Windows keys**; [basic editing](02-basic-editing.md)) |
| Repeat and undo | `.` (also in VISUAL), `u`, `Ctrl+R` (*new in 1.5.0* with counts: `3u`, `3 Ctrl+R`) |
| Toggling comments | *new in 1.4.0* `gc{motion}` `gcc` (a count is a number of lines), `gc` in VISUAL |

*New in 1.5.0*: in HTML, XML and PHP documents, typing the `>` of `<div>` in INSERT adds `</div>`, and typing `</` fills in the name of the open tag ([basic editing](02-basic-editing.md)). `u` takes back the closing tag as its own step, and `.` and macros repeat the added closing tag too. `:set noclosetag` turns it off.

When you turn on `:set autoindent` (`ai`), `Enter` in INSERT and `o` `O` `cc` `S` give the next line the same indent as the current line. It is off by default.

*new in 1.4.0* When you turn on `:set smartindent` (`si`), `Enter` in INSERT and `o` `O` indent the next line one level deeper after a line that ends in `{` or starts with `if` `else` `while` `do` `for` `switch`; a `}` typed first on a new line goes back to the indent of the line with the matching `{`, and a line starting with `#` loses its indent. It is off by default.

*new in 1.4.0* `gc` works like vim-commentary (the `gc` built into Neovim): it comments out the lines of the range, or uncomments them if all are comments. One space follows the mark, the mark goes at the shallowest indent, and blank lines are skipped. The marks are the same as `Ctrl+/` in Basic mode (see [Basic editing](02-basic-editing.md)). It does not write a register. `gcgc`, `gcu`, and the `gc` text object are not available yet.

### VISUAL and blocks

To select a block (a rectangular selection of the same columns across lines), use `Ctrl+V`.

| Category | Keys |
|---|---|
| Start selecting | `v` `V` `Ctrl+V`, `gv` to go back to the previous selection, `o` `O` to switch the end of the selection |
| Commands on the selection | `d` `x` `y` `c` `r` `J` `gJ` `X` `D` `Y` `C` `R` `s` `>` `<` `~` `u` `U` |
| Replace the selection by pasting | `p` `P` (`P` does not change the register) |
| Commands on a block | `$` `I` `A` `c` `C` `d` `x` `y` `r` `>` `<` `~` `u` `U`, block `p` `P`, `.` |

With block `p` `P`, if the column to paste at falls in the middle of a full-width character (such as a CJK character), Nib does not split the character; it fills the space before it with spaces.

### Registers and macros

| Category | Keys |
|---|---|
| Unnamed register | Used when you do not specify a register |
| Named registers | `"a` to `"z`; append with `"A` to `"Z` |
| Numbered registers | `"0` to `"9` |
| Small deletes and discarding | `"-` / `"_` |
| Windows clipboard | `"+` `"*`, `:set clipboard=unnamed` (shares the unnamed register with the clipboard) |
| Macros | `q{register}` to start recording and `q` to stop, `@{register}` `@@` (a count can be added). *new in 1.5.0* `q"` records into `"0`, the same as `q0` |
| The last `:` command | `":` (read-only; insert it with `":p` or `Ctrl+R :`), `@:` runs the same command again (a count can be added) |
| *new in 1.5.0* The last inserted text | `".` (read-only; as in Vim, `".p` `".P` type the insert again, and so does `Ctrl+R .` in INSERT; `@.` runs the text as commands) |
| *new in 1.5.0* The last search | `"/` (read-only; insert it with `"/p` or `Ctrl+R /`; the pattern of `:s` counts too) |
| *new in 1.5.0* The document name | `"%` (read-only; the whole path, the same as `:f`; empty for a document without a name) |

While a macro is being recorded, something like `recording @a` appears to the right of the mode in the status bar.

*new in 1.5.0* In NORMAL and VISUAL, the keys you have typed but not finished (`2d`, `"a`, `^W` for `Ctrl+W`, and so on) appear at the right of the status bar, just left of the line and column, written the way Vim writes them. In VISUAL, while no keys are pending, the size of the selection appears instead: the number of characters within one line (as `2-6`, 2 characters and 6 bytes, when the byte count differs, as with Japanese), the number of lines for several lines and for VISUAL LINE, and `3x5` (lines x columns) for VISUAL BLOCK. While they show, the status bar guide (`Ctrl+P` list, `F1` help) steps aside. Like Vim's `showcmd`, `:set noshowcmd` (`nosc`) turns it off. Nothing shows in INSERT. The size does not show for a selection of more than 32 KiB within one line.

*new in 1.5.0* `:reg` (`:registers`) and `:di` (`:display`) list the registers in the `Ctrl+P` panel the way Vim shows them (type, name, and the content cut to one line); typing `"` in `Ctrl+P` opens the same list. Names after the command (`:reg ab-`) show only those registers. `"+` and `"*` read the Windows clipboard only when you type `:reg` or `:di`.

### Search and substitute

| Category | Keys and commands |
|---|---|
| Search | `/` `?` `n` `N` `*` `#`, `Ctrl+G` `Ctrl+T` while typing, `:noh` |
| Search with an offset | *new in 1.5.0* `/find/e` (the end of the match) `/find/s+1` `/find/b-1` (from its start) `/find/+1` (lines) `/find/;/next/` (search again from there) |
| Select a match of the last search | `gn` `gN` (change matches one at a time with `cgn` and `.`) |
| Uppercase and lowercase | `:set ignorecase` / `:set smartcase` |
| Substitute | `:[range]s/find/replace/[flags] [count]` |
| Repeat a substitution | `:&` `:&&` `:~`, `&` `g&` in NORMAL |
| Delete or copy lines | `:[range]d` `:[range]y` |
| Move, copy, join, indent or put lines | *new in 1.4.0* `:[range]m {line}` `:[range]t {line}` (`:co`) `:[range]j[!] [count]` `:[range]> [count]` `:[range]< [count]` (`:>>` for two steps) `:[line]pu[!] [register]` |
| Rebuild indentation and runs of blanks with Tabs or spaces | *new in 1.4.0* `:[range]ret[ab][!]` (the whole text without a range; spaces with `expandtab`, Tabs otherwise. *New in 1.5.0*: with a number, such as `:retab 4`, the blanks are rebuilt for Tabs 4 columns wide without moving the text on screen, and the Tab width of that file becomes 4) |
| Align lines | *new in 1.5.0* `:[range]ce [width]` (center) `:[range]ri [width]` (right) `:[range]le [indent]` (left). The width is 80 when none is given. The indent follows `expandtab` and `tabstop` |
| Sort lines | *new in 1.5.0* `:[range]sor[t][!] [i] [u] [n\|x\|o\|b\|f] [/pattern/] [r]` (the whole text without a range; `!` reverses, `i` ignores case, `u` keeps one of equal lines, `n` `x` `o` `b` `f` sort on the decimal, hex, octal, binary or float number in the line, `/pattern/` compares what follows the match and `r` compares the match itself) |
| Read in another file | *new in 1.5.0* `:[line]r {file}` (below the line, `:0r` above the first line. The line breaks follow the current document) |
| Lines that match or do not match a pattern | `:g/find/d` `:v/find/d` `:g/find/s//replace/`, *new in 1.4.0* `:g/find/m0` `:g/find/t.` `:g/find/j` `:g/find/>` and the like |

- `hlsearch` (colors the matches) and `incsearch` (searches while you type) are on by default.
- On the `:` line and the search line, `↑` `↓` bring back commands and text you typed before.
- On the `:` line and the search line, `Ctrl+R {register}` inserts a register and `Ctrl+R Ctrl+W` inserts the word under the cursor. `Ctrl+B` `Ctrl+E` move to the start and end of the line, `Ctrl+←` `Ctrl+→` (also `Shift+←` `Shift+→`) move by words, `Ctrl+P` `Ctrl+N` bring back the previous and next history entries (not filtered by what you typed), and `Ctrl+J` works like `Enter`. While this line is open, `Ctrl+P` works as in Vim instead of opening the file list.
- For the substitute range, you can use `%` `N,M` `.` `$` `'<,'>` `'a,'b` `.,.+N`; for the flags, you can use `g` `i` `I` `n` `e` `&` `c`. Besides `/`, any character that is not a letter can be used as the separator.
- *new in 1.5.0* After the closing `/` you can write where to land, as in `/find/e`. `e` is the end of the match, and `s` and `b` are its start; each takes a number of characters such as `+1` or `-2`. A number alone (`/find/+1`) goes to the start of the line that many lines from the match. `n`, `N`, and an empty `/` use the same offset again, while `//` searches for the same text without it. `d/find/e` deletes through the last character of the match, and `d/find/+1` deletes whole lines. A `?` search is closed with `?`.
- *new in 1.5.0* A range can also be a search. `:/find/` moves to the next matching line, `:/start/,/end/d` deletes from one match to the other, and `:/find/s/old/new/` replaces on the matching line. `:?find?` searches upward, `:\/` `:\?` use the last search, and `:\&` uses the last substitute pattern. `:/find/+1` is the line below the match. A search in a range becomes the last search, so `n` `N` continue it.
- In the replacement, you can use `&`, `\0` to `\9` (groups from `\(` `\)`), `~` `\r` `\u` `\U` `\l` `\L` `\e`.
- A substitution made by one command is undone with one `u`. So are `:m` `:t` `:j` `:>` `:<` `:pu`, also when `:g` runs them.
- The destination of `:m` and `:t` can be written as `0` (above the first line), `N`, `.`, `$`, `'a` or `.+N`. `:pu` can also put at line `0` (above the first line), and puts the register as whole lines even when it holds characters or a block. `:pu +` reads the Windows clipboard.
- The supported pattern syntax is summarized in [Going further](#going-further-detailed-differences-from-vim) at the end of the chapter.

### Marks and jumps

| Category | Keys |
|---|---|
| Set and return to marks | `m{a-z}`, `'{a-z}` `` `{a-z} ``, *new in 1.5.0* `:[line]k{a-z}` `:[line]ma {a-z}` |
| Go to a byte | *new in 1.5.0* `:go [N]` (`[N]go`, counted from the start of the text) |
| Special marks | `''` (before the jump), `'.` (where you last changed), `'^` `` `^ `` (where you last left INSERT) |
| Jump list | `Ctrl+O` `Ctrl+I` |
| Change list | `g;` `g,` |

When you delete or add lines above a mark, the mark moves with them.

`:marks` (or `'` in `Ctrl+P`) lists the marks of the current file with a preview. Choosing one jumps to it, and `Ctrl+Shift+D` on a row deletes that mark. `:delmarks {names}` (for example `:delmarks a-c`) and `:delmarks!` delete marks.

*new in 1.5.0* `:ju` (`:jumps`) and `:changes` list the jump and change lists the way Vim shows them (`<` and `>` in `Ctrl+P` open the same lists); the `>` row is the current position. Choosing a row does not jump there.

### easymotion

In NORMAL or VISUAL, press `\\` (`\` twice) followed by one of the keys below, and small labels appear at the upper left of the places on screen you can jump to. Type the letters of a label to move there. Press `Esc` to cancel.

<!-- Screenshot: easymotion labels on the screen (to be added) -->

| Then press | Where labels appear |
|---|---|
| `w` / `b` | The start of each word after or before the caret |
| `e` | The end of each word after the caret |
| `j` / `k` | The first non-blank character of each line below or above the caret |
| `l` | The start of every visible word |
| `f` / `F` / `s` and one character | Each place with that character (`f` after the caret, `F` before it, `s` in both directions) |

- Words are divided the same way as with `w`, so labels also appear in Japanese text.
- After the jump, the position before the jump becomes the position you can go back to with `''`.
- You cannot use it after an operator, as in `d\\w`. When the window is split, labels appear only in the current window.

### Available `:` commands

| Category | Commands |
|---|---|
| Saving and quitting | `:w` `:w name` `:w! name` `:saveas name` `:saveas! name` `:q` `:q!` `:wq` `:x`, *new in 1.4.0* `:up` `:qa` `:qa!` (`:quitall`) `:w!` `:wq!` `:x!` `:up!` `:e!` and NORMAL `ZZ` `ZQ`, *new in 1.5.0* `:wa` `:wqa` `:xa` (`:wall` `:wqall` `:xall`) |
| Go to a line | `:{N}` |
| Substitute and line commands | `:s` `:&` `:&&` `:~` `:d` `:y` `:g` `:v`, *new in 1.4.0* `:m` `:t` `:co` `:j` `:>` `:<` `:pu`, *new in 1.5.0* `:ce` `:ri` `:le` `:r` `:k` `:ma` `:go` `:sort` (see [Search and substitute](#search-and-substitute) and [Marks and jumps](#marks-and-jumps) above) |
| Clear the search highlighting | `:noh` |
| Show the state | *new in 1.5.0* `:reg` `:di` `:ju` `:changes` (lists), `:mes` (the notice history; `:mes clear` empties it), `:f` and NORMAL `Ctrl+G` (file name and position), `:as` and NORMAL `ga` (the code of the character under the caret), `:pw` (the working folder) |
| Key mappings | `:map` `:nmap` `:imap` `:vmap` `:xmap` `:omap`, the `noremap` and `unmap` forms, `:let mapleader=` |
| Settings | `:set` (the table below and the [Settings](08-settings.md) chapter) |
| Tabs, split windows, and files | `:tabnext` `:tabprevious` `:tabnew` `:tabclose` `:tabs`, `:only`, `:e` `:b` `:ls`, `:grep` (the [Files and projects](04-files-and-projects.md) chapter); *new in 1.4.0* `:split` `:vsplit` `:new` `:vnew` `:close`, `:tabedit name` `:tabnew name` `:tabfirst` `:tabrewind` `:tablast` `:tabonly[!]` `:tabmove [N\|+N\|-N\|$]`, the buffer commands read as tab commands `:bnext` `:bprevious` `:bNext` `:bfirst` `:brewind` `:blast` `:bdelete[!]` `:enew`, and NORMAL `Ctrl+6` (`Ctrl-^`, the tab used before; `{N}Ctrl+6` goes to tab N) and `g<Tab>` |

`:tabonly` closes the saved tabs and keeps every tab with unsaved changes open. `:tabonly!` does not close those tabs either (as in Vim, the changes are not lost). `:bdelete!` throws away the unsaved changes of the current tab only and closes it.

*new in 1.5.0* `:mes` lists the notices this window showed in the status bar, oldest first, in the `Ctrl+P` panel (`|` in `Ctrl+P`). Up to 200 are kept until the window closes; they are not written to a file. Nib has no working folder, so `:pw` shows the `root` setting, or the folder of the current file when there is none.

Mappings you make with `:map` are saved in the settings file, and you can use them in Vim mode the next time you start Nib.

`:set` accepts the short Vim names (`hls` `is` `ic` `scs` `rnu` `so` `ws` `js` `cb` `et` `sw` `ts` `ww` `si`) and the same forms as Vim (several on one line, as in `:set ic scs`; `name?` `noname?` `name&` `name<` `name:val` `+=` `-=` `^=`; `:se` `:setl` `:setg`). The main settings related to Vim editing are as follows.

| Setting | What it does | Default |
|---|---|---|
| `hlsearch` / `incsearch` | Color the matches / search while you type | On |
| `ignorecase` / `smartcase` | Search without matching uppercase and lowercase | Off |
| `wrapscan` | After searching to the end of the document, continue from the start | On |
| `joinspaces` (`js`) | Put two spaces after a sentence end (`.` `!` `?`) when `J` and `:j` join lines; `:set nojoinspaces` puts one (*new in 1.5.0*) | On |
| `relativenumber` | Show line numbers as the distance from the caret line | Off |
| `scrolloff=` | The number of lines to keep above and below the caret | 0 |
| `autoindent` | Give the next line the same indent when you start a new line | Off |
| `shiftwidth=` (`sw`) | How many columns `>` and `<` move an indent (`0` follows `tabstop`) | 8 |
| `tabstop=` (`ts`) | *new in 1.5.0* The width of a tab character (1 to 9999), used on screen in both modes and to count columns | 8 |
| `expandtab` (`et`) | Write the indents of `>` `<`, `autoindent`, `smartindent` and `Ctrl+T` `Ctrl+D` in INSERT with spaces instead of tab characters | Off |
| `shiftround` (`sr`) | Round the indent to a multiple of `shiftwidth` with `>` and `<` | Off |
| `smartindent` (`si`) | Indent new lines in the C style after `{`, for `}` and for `#` lines | Off |
| `whichwrap=` (`ww`) | Keys that move to the next or previous line at a line's start or end (`b` `<BS>`, `s` `<Space>`, `h` `l`, `<` `>` for `<Left>` `<Right>` in NORMAL and VISUAL, `~`, `[` `]` for `<Left>` `<Right>` in INSERT) | `b,s` |
| `clipboard=unnamed` | Share the unnamed register with the Windows clipboard (`:set clipboard=` turns it off) | On |

### Not available yet

The following are not available in the current version.

- Uppercase marks (`'A` to `'Z`)
- `:f {name}` (renaming the file), jumping by choosing a row of the `:ju` `:changes` lists, the full-path form of `{N}Ctrl+G`, `:{N}mes`, the `"#` `"=` registers in `:reg`, the digraph (`Digr`) in `:as` `ga`, VISUAL `Ctrl+G` (Vim's Select mode; it does nothing), and showing the previous command in `":` of `:reg` (Nib shows the current `:reg` line), and INSERT `Ctrl+G j` `Ctrl+G k` (they do nothing on the right side of a `map`; `Ctrl+G u` and `Ctrl+G U` work)
- `:delmarks <` and `:delmarks >` (Nib keeps the previous selection as one value, so one end cannot be deleted alone)
- `:y` and `:pu` inside `:g` `:v`, `:m` and `:t` there with a destination other than `0` `$` `.` (such as `:g/find/m'a`), and commands other than `d` `s` `m` `t` `j` `>` `<` `k` `ma` `ce` `ri` `le`
- A search as the destination of `:m` and `:t` (`:m /find/`), and the print flags (`l` `p` `#`) after `:j` `:>` `:<`
- The registers `".` `"#` `"=` for `:pu`
- The read-only registers `"#` `"=`
- `Ctrl+D` (the list of candidates), `Ctrl+R Ctrl+L`, `Ctrl+R =` and the file-name keys `Ctrl+R Ctrl+F` `Ctrl+R Ctrl+P` (they insert nothing) on the `:` and search lines, the `"` mark while `Ctrl+R` waits for a register name, and `Ctrl+R Ctrl+W` taking the word from the position of an ongoing search
- Recording the word-by-word keys of the `:` and search lines (`Ctrl+←` and so on) in a macro
- `R` in NORMAL and `S` in VISUAL
- surround, and commentary's `gcgc`, `gcu`, and `gc` text object
- The indent settings `cindent` `copyindent` `preserveindent` `smarttab`, and `=` and `gq`
- Expanding `%` and `*` in file names for `:w` and similar commands
- `:b {N}` to go to a tab by number, `:bnext {N}` with a count, and `:tabmove #` (after the last used tab)
- More than two panes (with two panes, `:split` and the like only show a notice)

## Going further: Detailed differences from Vim

### Pattern syntax

Search and `:s` use the same pattern rules (the way you write the text to find). Of the `magic` syntax, the following are available.

- `.` `*` `^` `$` and character sets `[...]`
- Counts for a single character or group: `\+` `\=` `\?` `\{n}` `\{n,}` `\{,m}` `\{n,m}`, and the shortest match `\{-n,m}`
- Alternation `\|`, groups `\(` `\)` and `\%(` `\)`
- `\zs` `\ze`, which reset the start and end of the match

The following are not available yet.

- Switching the syntax with `\v` `\V` `\M`
- Patterns that span lines (`\n`, `\_s`, `\_.`, and so on)
- Backreferences inside the pattern (such as `\(a\)\1`)

When an expanded pattern would become very large (for example, when a single character is repeated more than 1,024 times), Nib shows the same message as Vim's E363 and does not search.

### Confirming substitutions

With the `c` flag, Nib asks at each match: `y` (replace), `n` (skip), `a` (replace all the rest), `q` (quit), or `l` (replace this one and quit). If you add the `c` flag to an `:s` inside `:g`, Nib currently rejects the command with a message. There is no feature that previews the result of a substitution while you type.

### Settings whose values cannot be changed

`:set` accepts values that are the same as the current ones (`magic`), but rejects different values (such as `nomagic`). A rejected line stops a macro or a `.` repeat at that point.

*new in 1.5.0* `:set` knows every option name Vim has. Options that do nothing in NeNe Nib are accepted with a one-line notice instead of being rejected (no beep, and macros keep running; the form of the value and the values you can choose are still checked as in Vim).

- Options with no effect (`termguicolors` `signcolumn` `shortmess` and others) say "No effect in Nib: name" and the value is not kept. `:set signcolumn?` answers Vim's default, as "No effect in Nib: signcolumn=auto".
- Options not supported yet (`history` `undolevels` `textwidth` `startofline` `cursorline` and others) say "Not supported yet: name". A value NeNe Nib already behaves as (`:set number`, as line numbers are always shown, or `:set history=100`) is accepted silently. `:set all` and `:set` alone (the list of options) and `:set all&` (reset everything) only show the same notice.
- Options NeNe Nib always has one value for (`laststatus=2` `ruler` `hidden` `nocompatible` `mouse=a` `backspace=indent,eol,start` and others) accept that value silently; other values are accepted too, with a notice such as "Nib always has laststatus=2".
- Options that would change how the text is read or saved (`fileencodings` `binary` `bomb` `endofline`, an `encoding` other than `utf-8`, `ambiwidth=double` and others) are rejected with the reason.
- A name Vim does not have is rejected with `E518: Unknown option: the name you typed`, as in Vim.

`whichwrap` is changed the same way as in Vim (for example `:set ww+=h,l,<,>,[,]` lets the arrows and `h` `l` cross lines). It is saved in the settings file, and Nib starts with `b,s` the first time (*new in 1.4.0*; if the settings file cannot be saved, the command is refused and the value does not change). As in Vim, the `h` and `l` flags also apply to `X` (`dh`) and to `x` `s` `<Del>` (`dl` `cl`). A flag Nib cannot place is reported as `E539: Illegal character`, without the character and the typed form that Vim adds (`<z>: ww=b,z`).

`shiftwidth`, `expandtab` and `shiftround` can be changed (for example `:set sw=4 et`), and they apply to `>` `<` (lines, VISUAL and blocks) and to the indent that `autoindent` gives a new line. They are saved in the settings file, and Nib starts with `sw=8` `noet` `nosr` the first time (*new in 1.4.0*; if the settings file cannot be saved, the command is refused and the value does not change). **Editing Indent Width** and **Indent: Spaces / Tabs** in **Settings** change the same values. `softtabstop` (`sts`; `0` at first, a negative value follows `shiftwidth`) can be changed and is saved too. In INSERT the `Tab` key types a tab character with `noexpandtab` and `sts=0`, fills spaces to the next stop with `expandtab`, and stops every `sts` columns when `sts` is not `0` (with `noexpandtab` the spaces fold into tab characters). When `sts` is not `0`, `Backspace` deletes a tab character, or spaces you did not just type in this insert, back to the previous `sts` stop, as in Vim (*new in 1.4.0*). As in Vim, `Ctrl+T` `Ctrl+D` in INSERT always round the indent to a multiple of `shiftwidth`, whatever `shiftround` says. `smartindent` is saved too: Nib starts with `nosi` the first time. Its `cinwords` stay at Vim's default (`if,else,while,do,for,switch`) and cannot be changed.

*New in 1.5.0*: `tabstop` (`ts`) changes the width of a tab character. The same value is used on screen, for the columns of `j` `k` and blocks, for `>` `<`, for the INSERT `Tab` key and for `:retab`, and in Basic mode too. Numbers outside 1 to 9999 are refused; as in Vim, the width is 8 after such a refusal.

*New in 1.5.0*: use `:setlocal` to change one file only (for example `:setlocal ts=4 sw=4`; it works for `tabstop`, `shiftwidth`, `expandtab` and `softtabstop`). A `:setlocal` value is not saved and lasts until you close the tab of that file. `:set` changes and saves the value in the settings, and takes off the `:setlocal` value of the current file. Other files where you have not used `:setlocal` follow the new `:set` value. `:setglobal` changes only the value in the settings. `:setlocal ts<` copies the value in the settings to the current file.

### Other differences

- `:set clipboard=unnamed` is on by default and is saved in the settings file (`:set clipboard=` turns it off). Before 1.4.0 it was off and lasted only until you closed the window.
- A macro or a `.` repeat can play back up to 100,000 keys in one run. If there are more, the rest are discarded and Nib shows a one-line message.
- In a file that ends with a line break, Nib does not count an empty line after the last line break (the same way Vim counts with `eol`). `G` and `:$` move to the line that has the last line break. The saved contents do not change.
- While you press `Ctrl+O` in INSERT and Nib is waiting for a NORMAL command, the status bar shows `(insert)`.
- Vim messages appear in English, whatever the display language.
- When `Ctrl+R` on the `:` or search line names a register of several lines, Vim inserts the line breaks as `^M`. Nib does not insert it and shows a one-line message instead (the input line holds a single line).
- After `:m` is undone, `Ctrl+R` (redo) leaves the cursor at a different place from Vim (Nib uses the same place as `u`). After `:t`, the cursor of `Ctrl+R` can also differ from Vim. The text is the same.
- After `:g/find/m$`, Vim's `'.` (last change) points at the original place of the last moved line; Nib points at the first moved line. With `:g/find/>`, the column of a mark on a re-indented line can differ from Vim.
- Nib refuses a command joined after `:retab` with `|`. `:retab x` gives E474 (Vim gives E475). Nib refuses `:retab` inside `:g`.
- Vim's `'[` `']` marks (the ends of the last changed text) do not exist yet.
- Nib refuses a command joined after `:sort` with `|`, `:sort l` (locale order) and `:sort` inside `:g`. Every flag error gives E474 (Vim also gives E475 and E654). Lines with NaN (`nan`) under `f` sort where `-inf` sorts in Nib.
- Nib refuses a command joined after `:k` `:ma` `:go` `:ce` `:ri` `:le` `:r` with `|`. Nib also refuses `:go` and `:r` inside `:g`.
- `:go` counts the bytes of the text from the start. Unlike Vim, it does not count the line breaks of the saved form (`:set ff=`).
- `:r` refuses a bare `:r` and `:r !{cmd}`. A file larger than 64 MiB cannot be read in yet (Nib shows a one-line notice).
- A command that writes into the read-only register `":`, such as `":cw` or `":c` in VISUAL, does nothing in Nib and beeps (Vim enters INSERT without deleting). After refusing `":dd` and the like, the cursor does not move, unlike Vim.

Next: [Files and projects](04-files-and-projects.md) covers tabs, **Files and Tabs** (`Ctrl+P`), the Explorer, and searching a project.
