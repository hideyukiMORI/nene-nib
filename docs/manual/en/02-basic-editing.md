# Basic editing

When the left side of the status bar shows `Basic`, NeNe Nib is in Basic mode, and you can write with the same keys as Notepad. This chapter first describes what works the same as in Notepad, and then what is unique to Nib. The [Vim editing](03-vim.md) chapter describes Vim mode.

> If the characters you type do not appear, you may be in Vim mode. Press `Ctrl+Shift+Space` to return to Basic mode.

## Select text

| To do this | Do this | What happens |
|---|---|---|
| Select a range | Hold down `Shift` and press an arrow key | Selects as far as the caret moves. |
| Select a range with the mouse | Drag | Selects the range you drag over. You can also drag backward. If you drag outside the text area, the text scrolls in that direction. |
| Extend the current selection | Hold down `Shift` and click | Keeps the start of the selection and selects up to where you click. |
| Place the caret | Click | The caret moves to where you click. |
| Select a word | Double-click | Selects the word you click. |
| Select a line | Triple-click | Selects the line you click. |
| Move selected text | Press on the selected text, drag, and release | The text moves to where you release. Hold `Ctrl` when releasing to copy it instead. While you drag, a vertical line shows where it will drop. Releasing inside the selection or where it was, or pressing `Esc`, changes nothing. One `Ctrl+Z` takes it back. Ordinary mode only; turn it off with `:set nodragdrop` or the settings drawer. |
| Select everything | `Ctrl+A` | Selects the whole document. |
| Clear the selection | `Esc` | Clears the selection. |

## Copy, cut, paste, and undo

| To do this | Do this | What happens |
|---|---|---|
| Copy | `Ctrl+C` (or `Ctrl+Insert`) | Copies the selected text to the clipboard. |
| Cut | `Ctrl+X` (or `Shift+Delete`) | Moves the selected text to the clipboard. |
| Paste | `Ctrl+V` (or `Shift+Insert`) | Pastes the clipboard contents. |
| Paste only the text | `Ctrl+Shift+V` | Pastes only the text on the clipboard. |
| Undo | `Ctrl+Z` | Undoes the last edit. |
| Redo | `Ctrl+Y` (or `Ctrl+Shift+Z`) | Redoes the edit you undid. |

The difference between `Ctrl+V` and `Ctrl+Shift+V` is described in [Paste text from a web page](#paste-text-from-a-web-page) below.

## Use the right-click menu

Right-click the text to open a menu with **Cut**, **Copy**, **Paste**, **Delete**, **Select all**, **Find**, and **Replace**. You can also open it with `Shift+F10` or the Menu key on your keyboard.

<!-- Screenshot: the right-click menu on the text (to be added) -->

## Move the caret

| To do this | Do this | What happens |
|---|---|---|
| Move one character at a time | `←` / `→` | Moves one character at a time. |
| Move to the line above or below | `↑` / `↓` | Moves one screen line at a time. |
| Move to the start or end of the line | `Home` / `End` | Moves to the start or end of the screen line. |
| Move one screen at a time | `PgUp` / `PgDn` | Scrolls one screen at a time, and the caret moves by the same amount. |
| Move to the start or end of the document | `Ctrl+Home` / `Ctrl+End` | Moves to the start or end of the document. |
| Move by words | `Ctrl+←` / `Ctrl+→` | Stops at word boundaries. |

By default, long lines wrap at the window width. Wrapping affects only the display; no line breaks are added to the text. `↑`, `↓`, `Home`, and `End` treat each wrapped screen line as one line.

Nib finds word boundaries the same way Notepad does.

- `Ctrl+→` moves past a word and the spaces after it, and stops at the start of the next word. At the end of a line, it stops once before the line break.
- `Ctrl+←` moves the same way in the opposite direction.
- In Japanese text, it stops where the kind of character changes, such as between kanji, hiragana, and katakana. A run of kanji is treated as one word.
- `_` is treated as a symbol, so in `foo_bar` it stops before and after `_`. A double-click selects all of `foo_bar` as one word.

### At the ends of the document and with a selection

Nib follows standard Windows behavior:

- If the caret is on the last line of the document (when the line is wrapped, its last screen line) and you press `↓`, the caret moves to the end of the document.
- If the caret is on the first line of the document (when the line is wrapped, its first screen line) and you press `↑`, the caret moves to the start of the document.
- If a range is selected and you press `←` without `Shift`, the caret moves to the start of the selection and the selection is cleared. With `→`, the caret moves to the end of the selection.
- While a range is selected, `↑`, `Home`, and `PgUp` move from the start of the selection, and `↓`, `End`, and `PgDn` move from the end of the selection.

## Delete text

| To do this | Do this | What happens |
|---|---|---|
| Delete the character before the caret | `Backspace` | Deletes one character before the caret. |
| Delete the character after the caret | `Delete` | Deletes one character after the caret. |
| Delete the previous word | `Ctrl+Backspace` | Deletes back to where `Ctrl+←` would stop. |
| Delete the next word | `Ctrl+Delete` | Deletes up to where `Ctrl+→` would stop. |

- If a range is selected, each of these keys deletes the selected range.
- Pressing `Ctrl+Backspace` at the start of a line deletes the line break between it and the previous line. From the start of an indented line, it deletes the indent, the line break, and any empty lines above, all at once. One `Ctrl+Z` brings it all back.
- In the search box and in **Files and Tabs** (`Ctrl+P`), you cannot yet move or delete by words.

## Paste text from a web page

Text you copy from a browser or a word processor is on the clipboard in two forms: plain text, and HTML that includes headings and links. In Nib, `Ctrl+V` pastes differently depending on the kind of document you have open.

| Open document | What `Ctrl+V` pastes |
|---|---|
| Markdown (a document format that uses symbols such as `#` and `**` for headings and bold; files such as `.md`) | Converts the HTML to Markdown and pastes it. Headings become `#`, bold becomes `**…**`, links become the text in `[ ]` followed by the destination in `( )`, and bulleted lists become `- `. |
| HTML, JavaScript, TypeScript | Pastes the HTML with its tags. |
| Other documents | Pastes only the text. |

- `Ctrl+Shift+V` pastes only the text in every kind of document. Use it when you do not want to bring formatting into a Markdown document.
- To paste HTML with its tags in any document, choose **Paste HTML Source** in **All Commands** (`F1`). This command has no key.
- If the HTML cannot be converted to Markdown, Nib pastes only the text.
- Whichever way you paste, one `Ctrl+Z` undoes it.

## Find, replace, and go to a line

| To do this | Do this | What happens |
|---|---|---|
| Find text | `Ctrl+F` | **Find:** appears at the bottom of the screen. Type the text to find and press `Enter` to move to the next match. |
| Find next | `F3` | Moves to the next match of the last text you searched for. |
| Find previous | `Shift+F3` | Moves to the previous match of the last text you searched for. |
| Replace | `Ctrl+H` | Type the text to find, and then type the replacement text when prompted. |
| Go to a line | `Ctrl+G` | Type a line number after **Line:** and press `Enter` to move to that line. |
| Close the input box | `Esc` | Closes **Find:** and the other input boxes. |

<!-- Screenshot: the Find: input box and the colored matches (to be added) -->

### Find text

- Matches are shown in the text while you are still typing.
- Matches are colored, and the one at the caret is outlined.
- `Enter` in **Find:** moves to the next match without closing the input box. When you are done, close it with `Esc`.
- The text you type is searched for exactly as typed. `.` and `*` also find those characters themselves.
- The search is case-sensitive. The [Settings](08-settings.md) chapter describes how to search without matching case.
- When nothing is found, and when the search wraps from the end of the document back to the start, a one-line message appears in English at the bottom of the screen.

### Replace text

1. Press `Ctrl+H`. **Find:** already contains the text you searched for last time.
2. Check the text to find and press `Enter`.
3. After **Replace "<text to find>" with:**, type the replacement text.
4. Press one of the following.

| Press | What happens |
|---|---|
| `Enter` | Replaces the current match and moves to the next one. Keep pressing `Enter` to replace matches one at a time. |
| `Ctrl+Enter` | Replaces every match in the document. One `Ctrl+Z` brings them all back. |

The replacement text is also inserted exactly as typed.

### Go to a line

After **Line:**, type a line number, or a line and column in the form `line:column` (such as `120:5`). If you type a number larger than the number of lines in the document, Nib moves to the last line.

### In Vim mode

In Vim mode, `Ctrl+F`, `Ctrl+H`, and `Ctrl+G` keep their Vim functions. To do the same things, choose **Find**, **Replace**, or **Go to Line** in **All Commands** (`F1`). The text you search for is shared by the two modes, so you can continue a search from Basic mode with `n` in Vim mode.

## Other Notepad commands

| To do this | Do this | What happens |
|---|---|---|
| Insert the date and time | `F5` | Inserts the current date and time at the caret. |
| Make text larger or smaller | `Ctrl++` / `Ctrl+-` / hold down `Ctrl` and turn the mouse wheel | Changes the size of the text in steps of 0.5 pt, between 8 and 40 pt. |
| Restore the text size | `Ctrl+0` | Returns the text to its default size. |
| Show only the text (Zen mode) | **Toggle Zen Mode** in **All Commands** (`F1`) | Hides the tab bar, status bar, line numbers, explorer, and minimap, and centers the text at 80 columns. Press `Esc` twice when it does nothing to come back (see "Zen mode" in [Settings](08-settings.md)). |
| Show full screen | `F11` | Spreads the window over the whole monitor. Press `F11` again to go back (see "Full screen" in [Settings](08-settings.md)). |
| Print | **Print** in **All Commands** (`F1`) | Choose a printer and print the current document. |

Printing has no key. In Notepad, `Ctrl+P` prints, but in Nib, `Ctrl+P` opens **Files and Tabs**.

## Comment and uncomment lines

*new in 1.4.0* `Ctrl+/` (**Toggle Line Comment** in the `F1` list) comments out the caret line or every selected line. If all of those lines are already comments, it uncomments them.

- The mark depends on the document's language (`//` for C, C++, JavaScript, and so on; `#` for Python, PowerShell, and so on; `--` for SQL and Lua). One space follows the mark, and uncommenting removes the mark together with one space after it.
- The mark goes at the shallowest indent of the lines. Blank lines are left alone.
- HTML, XML, and Markdown wrap each line in `<!-- -->`, and CSS in `/* */`.
- A selection that ends at the start of a line leaves that line out.
- Plain text and JSON have no comment mark, so the text is left as it is and a notice appears.
- One `Ctrl+Z` undoes it. In Vim mode, use `gc` (see [the Vim chapter](03-vim.md)).

## Expand HTML abbreviations (Emmet)

In HTML, XML, PHP, and Markdown documents, a short form such as `ul>li.item*3` (an Emmet abbreviation) can be expanded into real tags. Type the abbreviation left of the caret, then choose **Expand Emmet Abbreviation** from the `F1` list.

| You type | It becomes |
|---|---|
| `ul>li.item*3` | a `<ul>` with three `<li class="item"></li>` |
| `a` | `<a href=""></a>` |
| `div#main>p{Hello}` | a `<div id="main">` with `<p>Hello</p>` inside |
| `!` | an HTML5 skeleton |
| `li.item$@-*3` | *new in 1.5.0* numbered backwards `item3` `item2` `item1` (`$@3` starts at 3, `$@-3` counts down to 3) |
| `li.item$$*3` | `item01` `item02` `item03` (the number of `$` is the number of digits) |

After the expansion, the caret stops in the first empty attribute or empty tag. When there is a placeholder value, such as `text` in `input`, the value is selected, so typing replaces it (in Vim mode's INSERT, the caret stops at the start of the value). For something with no place to stop, such as `br`, the caret stops at the end of the expansion. One `Ctrl+Z` (`u` in Vim mode) brings the abbreviation back. *New in 1.5.0*: when there are two or more places to stop, `Tab` moves to the next one and `Shift+Tab` to the previous one (for `ul>li*3`, inside each of the three `<li>`). The walk ends at the last place, and `Tab` then indents as usual. With only one place to stop, such as `p` or `ul>li`, there is no walk, and `Tab` indents. In Vim mode's INSERT, `Tab` moves to the next one, and typing replaces a placeholder value. `Esc` stops the walk. The expansion keeps the line's indent, and one level is the `:set shiftwidth` value (one Tab by default). In Vim mode, choose it in INSERT mode. *New in 1.5.0*: in Vim mode's INSERT, pressing `Ctrl+Y` and then `,` also expands it (the same key as emmet-vim, in HTML, XML and PHP documents). When there is no abbreviation to expand on the left, and while recording a macro, `,` is typed as usual. If you write your own `imap <C-y>…`, your `map` comes first. If you chose **Use Windows keys** in **Vim Mode Keys**, `Ctrl+Y` is redo, so press `Ctrl+E` in INSERT instead (while the completion list is shown, `Ctrl+E` closes the list). *New in 1.5.0*: in Basic mode, in HTML, XML and PHP documents, `Tab` after an abbreviation expands it, and `Ctrl+E` does too (Tab expands where VS Code's Emmet does). When there is no abbreviation to expand on the left, right after a space, with a selection, inside a comment or `<script>` `<style>`, and inside an opening tag, `Tab` indents as before. While the completion list is shown, `Tab` accepts the list, and your own snippet's prefix comes before Emmet.

| What you typed (the caret at the end) | `Tab` |
|---|---|
| `ul>li*3` | Expands |
| `<li>a` | Expands to `<li><a href=""></a>` |
| `<p>Use a` | Expands (also in running text; **Strict Emmet Tab** below stops it) |
| `<p>90 km/h` | Expands (words joined by `/` or `*`, such as `and/or` and `w*h`, are read as abbreviations too; **Strict Emmet Tab** below stops this in running text) |
| `div ` (a space after it) | Indents |
| `<div clas` | Indents (inside a tag) |

You can choose where `Tab` expands in the settings: turn off **Expand Emmet with Tab** (`emmettab`) and only `Ctrl+E` expands; turn on **Strict Emmet Tab** (`emmetstrict`) and `Tab` expands only element names, aliases and abbreviations with symbols at the start of a line or right after `>` (`hello` and a word in running text keep `Tab`); turn on **Emmet Before Completion** (`emmetfirst`) and `Tab` after an abbreviation with symbols, such as `ul>li`, expands even while the completion list is shown. To expand with keys in Markdown documents too, turn on **Emmet in Markdown** (`emmetmarkdown`). Turning off **Expand Emmet with Keys** (`emmet`) stops the keys (the F1 list still expands), `Ctrl+Y ,` in Vim mode types `,`, and `Ctrl+E` in INSERT does nothing.

*New in 1.5.0*: Vue (`.vue`) and Svelte (`.svelte`) files expand with keys too, in the HTML form (on by default; turn off **Emmet in Vue** (`emmetvue`) or **Emmet in Svelte** (`emmetsvelte`)). `Tab` inside `<script>` and `<style>` does not expand and indents as before. In JSX (`.jsx`) and TSX (`.tsx`) files, turn on **Emmet in JSX and TSX** (`emmetjsx`) to expand with keys in the JSX form: `class` becomes `className`, `for` becomes `htmlFor` and an empty tag is written `<br />` (`..a` gives `styleName={styles.a}`, `.{cls}` gives `className={cls}` and `Foo.Bar` is a component name). In JSX, `Tab` expands where VS Code does: after the `>` that ends a tag (`return <ul>li*3`) and also in JavaScript code where no `<` or `>` comes before it (`const x = foo` gives `const x = <foo></foo>`). To keep `Tab` for indenting in code, turn on **Strict Emmet Tab** (`emmetstrict`); it expands only at the start of a line and right after a `>`. `Ctrl+E` and the F1 list expand anywhere. In Svelte, an abbreviation that starts with `{` (such as `{count}`) is an expression, so `Tab` does not expand it. Limits: Vue and Svelte have no tokenizer, so a `<script>` or `<style>` inside a comment (`<!-- <script> -->`) is also read as the start of a section. With **Strict Emmet Tab** in JSX, a word that starts with a capital letter (`<p>Hello`) still expands as a component name. A method call continued at the start of a line (`.then`) expands to `<div className="then">`, as in VS Code. `.js` and `.ts` files are not covered.

### Wrap the selection with an abbreviation

*New in 1.5.0*: select some text and choose **Wrap with Emmet** from the `F1` list, and **Abbreviation to wrap with:** appears at the bottom of the window. Type an abbreviation and press `Enter`, and the selected text goes inside its tags. With nothing selected, the text of the line with the caret is wrapped and its indent stays (also in NORMAL and INSERT in Vim mode). `Esc` changes nothing. One `Ctrl+Z` (`u` in Vim mode) brings the text back. It works in the same languages as expanding an abbreviation.

| Selected text | Abbreviation you type | Result |
|---|---|---|
| `Hello` | `p` | `<p>Hello</p>` |
| Three lines | `div` | The three lines inside one `<div>` |
| Three lines | `ul>li*` | One `<li>` for each line (a `*` without a number repeats once per line and skips empty lines) |
| Three lines | `ul>li[title=$#]*>{$#}` | The line's text goes where `$#` is |
| `www.example.com` | `a` | `<a href="http://www.example.com">www.example.com</a>` (`mailto:` for an email address) |

The line breaks and the indent of the selected text are kept. In Vim mode, wrapping a VISUAL or VISUAL LINE selection takes you back to NORMAL. A block selection (VISUAL BLOCK) cannot be wrapped, and nothing can be wrapped while a macro is being recorded.

## Close tags automatically

*New in 1.5.0*: in Basic mode and in Vim mode's INSERT, in HTML, XML and PHP documents, typing the `>` of `<div>` adds `</div>` and leaves the caret between the tags. Typing `</` fills in the name of the nearest open tag.

| Before (`\|` is the caret) | You type | After |
|---|---|---|
| `<div class="a"\|` | `>` | `<div class="a">\|</div>` |
| `<ul><li>a</li><\|` | `/` | `<ul><li>a</li></ul>\|` |
| `<br\|` | `>` | `<br>\|` (an element with no closing tag) |

- The first `Ctrl+Z` takes back only the added closing tag (or the filled name). What you typed stays.
- In Vim mode, after typing `i<div>hi` and `Esc`, the first `u` takes back `hi`, the second the closing tag and the third the typed `<div>`. `.` and macros (`q`) repeat the added closing tag like typed text (switching the setting after recording does not change the result). When `>` is mapped, as with `:inoremap >`, the mapping comes first and no closing tag is added.
- Nothing is added for elements with no closing tag, such as `<br>` and `<img>` (in HTML and PHP), for tags ending in `/>`, when the same closing tag is already right after the caret, inside comments and quotes, in the contents of `<script>` and `<style>`, and in PHP code.
- Nothing is added for pasted text, for text committed by an input method, or in a very long line (over 16,384 characters).
- `</` fills in a name only when the opening tag is within the 64 KB before the caret. A `<li>` or `<p>` whose closing tag was left out counts as open.
- To turn it off, turn off **Close Tags Automatically** (`closetag`) in the settings.

## Indent with the Tab key

*new in 1.4.0* In Basic mode, `Tab`, `Shift+Tab` and `Backspace` handle indentation as VS Code does. The indent width and whether to write spaces or Tabs follow **Editing Indent Width** and **Indent: Spaces / Tabs** in **Settings** (the same values as `:set shiftwidth` and `:set expandtab` in Vim mode). If you have not changed them (Tabs), `Tab` and `Backspace` without a selection still type one Tab and delete one character.

- `Tab` without a selection, when indenting with spaces, types spaces up to the next indent position. On a line of only spaces and Tabs (or an empty line) that does not start with one level of spaces, it makes the line one level of spaces.
- With part of one line selected, `Tab` replaces the selection with the spaces up to the next indent position (one Tab when indenting with Tabs).
- With a selection over two or more lines, or of a whole line, `Tab` indents the selected lines one level. `Shift+Tab` takes one level off the selected lines (the caret line without a selection). A selection that ends at the start of a line leaves that line out. With two or more lines, empty lines get no indent.
- One level is the indent width of spaces when indenting with spaces, and one Tab when indenting with Tabs. An indent at an odd position goes to the next (or previous) level position.
- When indenting with spaces, `Backspace` inside the indentation at the start of a line deletes back to the previous indent position.
- After indenting lines, the same lines stay selected. One `Ctrl+Z` undoes it.

## Turn indentation into Tabs or spaces

*new in 1.4.0* Choose "Indent with Spaces" or "Indent with Tabs" from the `F1` list to change the indentation at the start of lines in one go. With a selection, only the lines the selection touches change (a selection that ends at the start of a line leaves that line out); without one, the whole document changes. Tabs and spaces inside a line are left alone. Both commands work in either mode. They have no key yet.

Both count the indentation in levels. Each Tab in the indentation is one level, and every indent width of spaces (the value of `:set shiftwidth` in Vim mode, 8 by default) is one level; spaces left over stay as they are.

- "Indent with Spaces" writes each level as spaces of the indent width.
- "Indent with Tabs" writes each level as one Tab and keeps the leftover spaces.
- Choosing the same command twice changes nothing the second time, and going to spaces and back to Tabs keeps the number of levels.
- When the indent width and the Tab width (both 8 at first) are different, the text moves on screen (for example, with an indent width of 4 and a Tab width of 8, four spaces become one Tab shown 8 columns wide). *New in 1.5.0*: set **Tab Width** in **Settings** to the same number as the indent width, and nothing moves.

A one-line notice tells how many lines changed, and one `Ctrl+Z` (`u` in Vim mode) undoes it. When there is nothing to change, the text stays as it is and a notice says so.

## Going further: Characters with accents and dakuten

Some characters are written with an accent added after them as a separate character. Japanese text can do the same with dakuten (the voicing mark on kana): for example, "が" can be written as "か" followed by a combining dakuten. Variation selectors, which choose the glyph of a kanji such as one in a person's name, are also added after the preceding character in the same way.

In Basic mode, Nib handles these characters as follows.

| Press | What happens |
|---|---|
| `←` / `→` | Moves past the base character together with the accents and dakuten after it and the first variation selector, as one character. |
| `Delete` | Deletes the same group at once. Any variation selectors that follow are deleted with it. |
| `Backspace` | Deletes accents and dakuten one at a time. For "が", it deletes only the dakuten and leaves "か". A variation selector is deleted together with the character before it. |

Emoji joined to look like one (such as family emoji), emoji with a skin tone, and flags are not yet treated as one character.

Next: [Vim editing](03-vim.md) covers what you can do after switching to Vim mode with `Ctrl+Shift+Space`.
