# Settings

You can change NeNe Nib's settings in two ways. You can use the **Settings** panel, which opens on the right when you press `Ctrl+,` and lets you see the items and change them with the mouse or the keyboard. Or you can use `:set` and related commands, which also reach items that are not in **Settings**. This chapter explains how to use both, and lists the main settings.

> Items that are not in **Settings** (such as case-insensitive search) are changed with settings commands. You can use commands in Basic mode too: press `Ctrl+P` and type `:`.

## Use the Settings panel

| To do this | Do this | What happens |
|---|---|---|
| Open **Settings** | `Ctrl+,` (or **Settings** in **All Commands** (`F1`)) | **Settings** opens on the right of the window. The text stays visible. |
| Choose an item | `↑` / `↓` (or `Tab`) | The chosen item is outlined. *new in 1.5.0* Its description, up to three lines, appears below the list (not in a short window; in a narrow window, a long description may end with "…"). |
| Turn an item on or off | Press `Space` or click the switch | The setting changes right away. |
| Change a value one step at a time | `←`, `→` | Values such as the color scheme or the font size change to the previous or next value. |
| Choose from a list of values | Click the value, or press `Enter`, `Space`, `Alt+↓`, or `F4` | A list opens. Choose a value with `↑` / `↓` and press `Enter` to apply it. |
| Go to a section | `Ctrl+1` to `Ctrl+6` | Moves to the **Display**, **Text**, **Editing**, **Panes**, **Features**, or **Language Server** section. |
| Find an item | Type in **Search settings** at the top | Only items whose name, description, or `:set` name matches are shown. |
| Go back to the settings you had when you opened it | Click **Revert** | Restores the state from when you opened **Settings**. |
| Close | `Esc`, `Ctrl+,`, **Close**, ✕, or click outside **Settings** | Closes **Settings** and saves your settings. |

<!-- Screenshot: the whole Settings panel (to be added) -->

- Changes appear on the screen right away. They are saved when you close **Settings**.
- **Settings** also closes and saves when you click the text, type, or switch tabs. Scrolling the text with the mouse wheel, or turning the wheel while holding `Ctrl`, does not close it.
- While you are searching for an item, `Space` types a space in the search text.
- A list of values shows up to 10 rows, and the current value has a ✓. `Esc`, `Alt+↑`, and `F4` close only the list. `Tab` applies the chosen value and closes the list. Type the first letter of a value to move to a value that starts with it.

### Find items by section

| Section | Items |
|---|---|
| **Display** | **Color Scheme**, **Display Language**, **Shortcut Guide**, **Indent Guides** and their colors and width, **Invisible Characters** and the marks for each kind, **Idle Play** and the plays it chooses from |
| **Text** | **Font** (the font name; display only), **Font Size** |
| **Editing** | **Wrap Lines**, **Auto Indent**, **Caret Motion**, **Caret Motion Time**, **Typing Sparks**, **Ghost Text**, **Suggest While Typing**, **Suggest While Typing in Vim**, **Drag Selected Text**, **Completion Snippets**, **Completion Auto Import**, **Vim Mode Keys**, **Vim Mode Key List** (version 1.5.0 and later), **Editing Indent Width**, **Indent: Spaces / Tabs**, **Tab Width**, **Use Windows Clipboard for Vim Copy and Paste** |
| **Panes** | **Explorer** (the file tree pane), **Finder Preview** (the preview in **Files and Tabs**), **Pane Resize Step**, **Vim Pane Resize Step** |
| **Features** | **Matching Brackets** (always on), **Minimap**, **Language Server (LSP)** |
| **Language Server** | A language server for each language (explained in the [Language servers](06-language-servers.md) chapter) |

### Balance features and speed

Above the **Features** section, you see "Estimated time per keystroke with these settings". This is an estimate of the time from one key press until the result appears on the screen. It is a base time measured on the developer's PC, plus the time for each feature you have turned on. The lower the estimate, the more quickly the screen keeps up with your typing, so it helps you decide which features to turn on. Each feature row shows its effect on speed as a number of ● marks. The number of ● marks is also based on numbers measured on the developer's PC. These are not times measured on your PC.

You can switch features as a group with the three buttons below it.

| Button | What happens |
|---|---|
| **Speed First** | Turns on only the features that do not affect speed. |
| **Recommended** | Turns on features up to those with a small effect. This is the default. |
| **All On** | Turns on all features. |

## Use settings commands

Where you type a command depends on the mode.

| Mode | Do this |
|---|---|
| Vim mode | In NORMAL, press `:`, and `:` appears at the bottom of the window. Then type something like `set ignorecase` and press `Enter`. |
| Basic mode | Press `Ctrl+P` and type `:` to show the list of commands. Then type something like `set ignorecase` to narrow the list, and press `Enter`. |

The `:` list in **Files and Tabs** works in Vim mode too. You do not have to remember every command: type `:set` and the available commands are listed. You can also type a command with a value, such as `:set scrolloff=3`, and press `Enter` to run it. A candidate that ends with `=` (a setting that takes a value, such as `:set root=` or `:set clipboard=`) is not run when you only pick it from the list. It puts that text in the input line and waits after the `=`; type the value and press `Enter`. To leave the value empty, press `Enter` once more.

- On the `:` line in Vim mode, you can complete command and theme names with `Tab` and `Shift+Tab`. *new in 1.5.0* The names of commands that work without an argument, such as `tabedit`, `split` and `registers`, are candidates too (also in the `:` list of `Ctrl+P`, when you type a name from its start). The names of commands that change the text, such as `:sort`, are not. Press `Esc` to stop typing.
- Add `?` at the end, as in `:set ignorecase?`, to see the current value.
- Add `&` at the end, as in `:set ignorecase&`, to restore the default value.
- You can put two or more settings on one line, as in `:set ic scs`.
- Many settings can also be typed with the same short names as in Vim, such as `ic` (`ignorecase`).
- Settings commands take effect right away. Settings that are saved are saved at that moment.

## Search without matching case

By default, search matches uppercase and lowercase exactly. To search without matching case, turn on `ignorecase`. This setting is not in **Settings** or in **All Commands**, so you change it with a command.

### Change it in Basic mode

1. Press `Ctrl+P`.
2. Type `:set ignorecase`. "set ignorecase" remains in the list.
3. Press `Enter`.

Searches with `Ctrl+F`, `F3`, and `Shift+F3`, and the text you search for in replace with `Ctrl+H`, now ignore case. To go back, follow the same steps and choose `:set noignorecase`.

### Change it in Vim mode

In NORMAL, type `:set ignorecase` (short form `:set ic`) and press `Enter`. Searches with `/`, `?`, `n`, and `N` now ignore case. To go back, type `:set noignorecase` (`:set noic`).

### Match case only when you type uppercase (smartcase)

If you turn on `smartcase` (short form `scs`) in addition to `ignorecase`, search matches case only when the search text contains at least one uppercase letter. For example, `nib` matches both `Nib` and `NIB`, while `Nib` matches only `Nib`. `smartcase` works only when `ignorecase` is on.

| Search text | `ignorecase` only | `ignorecase` and `smartcase` |
|---|---|---|
| `nib` | Matches `nib`, `Nib`, and `NIB` | Matches `nib`, `Nib`, and `NIB` |
| `Nib` | Matches `nib`, `Nib`, and `NIB` | Matches only `Nib` |

Both settings are saved and are still in effect when you start Nib again. Project search with `Ctrl+Shift+F` always ignores case, whatever these settings are.

## Look up the main settings

Settings that have a name in the "Settings item" column can also be changed in **Settings**.

### Search

| To do this | Command | Settings item | Default |
|---|---|---|---|
| Search without matching case | `:set ignorecase` (`ic`) | None | Off |
| Match case only when you type uppercase | `:set smartcase` (`scs`) | None | Off |
| In Vim mode search, highlight every match | `:set hlsearch` (`hls`), `:set nohlsearch` | None | On |
| In Vim mode search, show matches while you type | `:set incsearch` (`is`), `:set noincsearch` | None | On |
| In Vim mode search, continue from the beginning after reaching the end of the document | `:set wrapscan` (`ws`), `:set nowrapscan` | None | On |

### Display

| To do this | Command | Settings item | Default |
|---|---|---|---|
| Wrap long lines | `:set wrap`, `:set nowrap` | **Wrap Lines** | On |
| Show line numbers relative to the caret line | `:set relativenumber` (`rnu`) | None | Off |
| Always keep N lines visible above and below the caret | `:set scrolloff=3` (`so=3`) | None | 0 |
| Show shortcut hints in empty documents and the status bar | `:set guide`, `:set noguide` | **Shortcut Guide** | On |
| Change the display language | `:set language=ja`, `en`, `zh-hans`, `system` | **Display Language** | **Match Windows** |
| Change the theme | `:colorscheme <name>` | **Color Scheme** | **Match Windows** |
| Change the font size | `:set fontsize=18` | **Font Size** | 13.5 pt |
| Change the font | `:set guifont=<name>` (add `:h<size>` to change the size too) | None (**Font** is display only) | Cascadia Code |
| Show the Explorer on the left | `:set explorer`, `:set noexplorer` | **Explorer** | Off |
| Show line breaks, Tabs, ideographic spaces and spaces as marks over the text (version 1.3.0 and later) | `:set list`, `:set nolist` | **Invisible Characters** | Off |
| Choose which kinds of marks to show | `:set listeol` (line breaks), `:set listtab` (Tabs), `:set listwidespace` (ideographic spaces), each with a `no` form such as `:set nolisttab` | **Line Break Marks**, **Tab Marks**, **Ideographic Space Marks** | On |
| Choose where spaces get a mark | `:set listspace=trail`, `all` or `none` | **Space Marks** | Line end only (`trail`) |

### Editing and features

| To do this | Command | Settings item | Default |
|---|---|---|---|
| In Vim mode, copy the indent of the previous line on a new line | `:set autoindent` (`ai`) | **Auto Indent** | Off |
| Use language servers | `:set lsp`, `:set nolsp` | **Language Server (LSP)** | Off |
| Set how many columns `>` and `<` in Vim mode, and `Tab` and `Shift+Tab` in Basic mode when indenting with spaces, move an indent (Basic mode from 1.4.0; 1 to 16 in Settings; `:set` also takes 0, which follows the Tab width, and larger values; version 1.4.0 and later) | `:set shiftwidth=4` (`sw=4`) | **Editing Indent Width** | 8 |
| Write indents with spaces instead of tab characters, in Vim mode and with the `Tab` key in Basic mode (version 1.4.0 and later) | `:set expandtab` (`et`), `:set noexpandtab` | **Indent: Spaces / Tabs** | Off (**Tabs**) |
| Set the width of a tab character (both modes; 1 to 16 in Settings, 1 to 9999 with `:set`; `:setlocal ts=4` for one file only; version 1.5.0 and later) | `:set tabstop=4` (`ts=4`) | **Tab Width** | 8 |
| In Vim mode, round the indent to a multiple of `shiftwidth` with `>` and `<` (version 1.4.0 and later) | `:set shiftround` (`sr`) | None | Off |
| In Vim mode, indent new lines in the C style (version 1.4.0 and later) | `:set smartindent` (`si`) | None | Off |
| In Vim mode, the width at which the INSERT `Tab` and `Backspace` keys stop (0 means not used, a negative value follows `shiftwidth`; version 1.4.0 and later) | `:set softtabstop=4` (`sts`) | None | `0` |
| In Vim mode, choose which keys move to the next or previous line at a line's start or end (version 1.4.0 and later) | `:set whichwrap=b,s` (`ww`) | None | `b,s` |
| In Vim mode, use the Windows clipboard for copy and paste | `:set clipboard=unnamed`, `:set clipboard=` (off) | **Use Windows Clipboard for Vim Copy and Paste** | On (since 1.4.0) |
| In Vim mode, show the keys typed so far and the size of the VISUAL selection at the right of the status bar (*new in 1.5.0*) | `:set showcmd` (`sc`), `:set noshowcmd` | **Show Pending Keys** | On |
| In Vim mode, put two spaces after a sentence end (`.` `!` `?`) when `J` and `:j` join lines; with `nojoinspaces`, one space (*new in 1.5.0*) | `:set joinspaces` (`js`), `:set nojoinspaces` | None | On |
| Show faintly at the line end what `Tab` would put in from the completion list (version 1.4.0 and later) | `:set ghosttext`, `:set noghosttext` | **Ghost Text** | On |
| Open the completion list when you start typing a name, in Basic mode with a language server (not in comments or strings; version 1.4.0 and later) | `:set quicksuggest`, `:set noquicksuggest` | **Suggest While Typing** | On |
| The same in the INSERT mode of Vim mode (version 1.4.0 and later) | `:set quicksuggestvim`, `:set noquicksuggestvim` | **Suggest While Typing in Vim** | Off |
| Drag selected text with the mouse to move it; hold `Ctrl` when releasing to copy it, in Basic mode (version 1.4.0 and later) | `:set dragdrop`, `:set nodragdrop` | **Drag Selected Text** | On |
| Insert snippets from the language server with fields to fill, and move between them with `Tab` and `Shift+Tab` (version 1.4.0 and later) | `:set snippets`, `:set nosnippets` | **Completion Snippets** | On |
| Expand your own snippet with `Tab` when the word before the caret is its prefix, in Basic mode (version 1.4.0 and later) | `:set snippettab`, `:set nosnippettab` | **Expand Snippets with Tab** | On |
| The same in the INSERT mode of Vim mode (version 1.4.0 and later) | `:set snippettabvim`, `:set nosnippettabvim` | **Expand Snippets with Tab (Vim)** | Off |
| In HTML, XML and PHP, keys expand the abbreviation left of the caret: `Tab` or `Ctrl+E` in Basic mode, `Ctrl+Y ,` in the INSERT mode of Vim mode (`Ctrl+E` with **Use Windows keys**). The F1 list still expands when this is off (*new in 1.5.0*) | `:set emmet`, `:set noemmet` | **Expand Emmet with Keys** | On |
| Also expand with `Tab` in Basic mode. When off, the key is `Ctrl+E` only (*new in 1.5.0*) | `:set emmettab`, `:set noemmettab` | **Expand Emmet with Tab** | On |
| Expand with keys in Markdown documents too (*new in 1.5.0*) | `:set emmetmarkdown`, `:set noemmetmarkdown` | **Emmet in Markdown** | Off |
| `Tab` expands only element names, aliases and abbreviations with symbols at the start of a line or right after `>` (*new in 1.5.0*) | `:set emmetstrict`, `:set noemmetstrict` | **Strict Emmet Tab** | Off |
| While the completion list is shown, `Tab` after an abbreviation with symbols (such as `ul>li`) expands Emmet (*new in 1.5.0*) | `:set emmetfirst`, `:set noemmetfirst` | **Emmet Before Completion** | Off |
| Expand with keys in `.jsx` and `.tsx` files too, in the JSX form (`className`, `htmlFor`) (*new in 1.5.0*) | `:set emmetjsx`, `:set noemmetjsx` | **Emmet in JSX and TSX** | Off |
| Expand with keys in the template of `.vue` files too (`Tab` does not expand inside `<script>` or `<style>`) (*new in 1.5.0*) | `:set emmetvue`, `:set noemmetvue` | **Emmet in Vue** | On |
| Expand with keys in the markup of `.svelte` files too (the same) (*new in 1.5.0*) | `:set emmetsvelte`, `:set noemmetsvelte` | **Emmet in Svelte** | On |
| In HTML, XML and PHP, typing `>` at the end of an opening tag adds its closing tag, and `</` fills in the name of the open tag, in Basic mode and Vim mode's INSERT (*new in 1.5.0*) | `:set closetag`, `:set noclosetag` | **Close Tags Automatically** | On |
| Apply the extra edits a completion brings (such as an import at the top of the file) together with it; one undo takes them back together. While it is off, completions with extra edits are left out of the list (version 1.4.0 and later) | `:set autoimport`, `:set noautoimport` | **Completion Auto Import** | On |
| Reload a file another app changed when it has no unsaved changes, without asking; saving still asks while it is off (*new in 1.5.0*) | `:set autoread`, `:set noautoread` | **Reload Outside Changes** | On |

The settings listed here are saved and are still in effect when you start Nib again. However, these four are not saved. They return to their defaults when you start Nib again.

- `hlsearch`
- `incsearch`
- `wrapscan`
- `joinspaces`

- These twenty-two (`showcmd`, `ghosttext`, `quicksuggest`, `quicksuggestvim`, `dragdrop`, `snippets`, `snippettab`, `snippettabvim`, `emmet`, `emmettab`, `emmetmarkdown`, `emmetstrict`, `emmetfirst`, `emmetjsx`, `emmetvue`, `emmetsvelte`, `closetag`, `autoimport`, `autoread`, `typewriter`, `typewriter_office`, `typewriter_electric`) are saved on the `features=` line of the settings file. A line is written only when the setting differs from its default: `no_` plus the name for one that is on by default and that you turned off, as in `features=no_dragdrop`, and `quicksuggestvim`, `snippettabvim`, `emmetmarkdown`, `emmetstrict`, `emmetfirst`, `emmetjsx`, `typewriter`, `typewriter_office` or `typewriter_electric` when you turned it on.
- `scrolloff` is a number from 0 to 999, and it works in both Basic mode and Vim mode.
- `autoindent` works on line breaks in INSERT in Vim mode, and with `o`, `O`, `cc`, and `S`.
- The settings for themes, font size, font, wrapping, line numbers, and effects are explained in the [Themes and appearance](07-themes.md) chapter.
- You can also change the display language with **Choose Display Language** in **All Commands** (`F1`). `:set language?` shows the current setting and the language actually in use.
- `:set number` and `:set nonumber` are not available. Line numbers are always shown.

## Remember the window position and size

- When you close the window, NeNe Nib remembers its position, size, and maximized state, and opens there the next time. This is on from the start.
- `:set norestorewindow` (or `:set norsw`) stops remembering, and `:set restorewindow` turns it back on. You can also switch it with **Remember Window Position and Size** in **All Commands** (`F1`). The change is saved at once.
- If the window cannot be placed at its old position or size, for example after you disconnect a monitor or change the screen resolution, it opens in the middle of the screen (maximized if it was maximized).
- The record is saved in `window.v1` in `%LOCALAPPDATA%\NeNeNib`. When two windows are open, the one closed last is remembered.

## Full screen

- `F11` (in both Basic mode and Vim mode) spreads the window over the whole monitor. Press `F11` again to go back to the earlier position and size; a window that was maximized goes back to maximized. You can also switch it with **Toggle Full Screen** in **All Commands** (`F1`).
- The tab bar, the status bar, and the explorer stay on screen while the window is full screen.
- Double-clicking an empty part of the tab bar, or the □ button at the right of the bar, also goes back. `Esc` does not. While the window is full screen, you cannot resize or move it by its edges or the tab bar.
- The window stays full screen when you minimize it and bring it back. If you move it to another monitor, it covers that monitor.
- `F11` does not work while the **Settings** panel or the right-click menu is open. Close it first.
- If the earlier position and size no longer fit on a screen when you go back (for example, you unplugged that monitor or lowered the resolution while the window was full screen), the window goes back to the default size in the middle of the current screen.
- If you close the window while it is full screen, NeNe Nib remembers the position and size from before full screen. The next start does not begin in full screen.

## Zen mode *new in 1.5.0*

- **Toggle Zen Mode** in **All Commands** (`F1`, in both Basic mode and Vim mode) hides the tab bar, the status bar, the line numbers, the explorer, and the minimap, and shows the text in the middle of the window, 80 columns wide. In a narrow window it takes the width minus a small margin on each side.
- Only a small line stays at the bottom: the mode in Vim mode, the caret line ("Line 5"), and the mark while a macro is recorded. The character count of the document ("2,184 chars", line breaks not counted) follows the line; it is not shown for a document over 1 MiB. Notices such as a save or a search hit, and the `:` and `/` input lines, appear in the same place.
- Choose **Toggle Zen Mode** again, or press `Esc` twice when it does nothing, to come back (in Vim mode, `Esc` in NORMAL with no command waiting; in Basic mode, `Esc` with no selection). Another key or a click in between starts the count again. The repeats of a held `Esc` key are not counted as the second press. The `Esc` that leaves INSERT is not counted either, so pressing `Esc` twice from INSERT keeps Zen mode.
- When the window is split, only the side you are working in is shown. The split comes back when you leave. When only the Markdown preview is shown, the preview uses the same width.
- The explorer and minimap settings do not change while they are hidden. They come back as they were. In Zen mode, `Ctrl+Shift+E` (move to the explorer) does nothing.
- You can move the window by dragging the top edge (where the tab bar was). To close or maximize, use `Alt+F4` or `Win+Up`, or leave Zen mode first.
- Zen mode and full screen (`F11`) switch separately. With both on, the text sits in the middle of the whole monitor.
- Zen mode is not saved. The next start always begins in the usual layout.

## Save settings

- Settings you change in **Settings** are saved when you close **Settings**.
- Settings you change with `:set` or `:colorscheme` are saved at that moment.
- If settings cannot be saved, a one-line message appears. If they cannot be saved when you close **Settings**, Nib tries again when you close the window.
- Settings are saved in `settings.v9` in `%LOCALAPPDATA%\NeNeNib`. The location is explained at the end of the [Installing and first start](01-install.md) chapter.

## Write customizations by hand in `.nibrc` *new in 1.5.0*

Put a text file of the same lines you type after `:` for `:set` and `:map`, and NeNe Nib layers it over your settings at every start (much like Vim's `vimrc`).

- The file is `%USERPROFILE%\.nibrc` (directly in your user folder). Only when it is missing, `%USERPROFILE%\.config\nib\nibrc` is read. When both exist, only the one in your user folder is read.
- Write one command per line, the same way you type it after `:`. A `:` at the start of a line is allowed.

```vim
" a line starting with " is a comment
set nowrap
set scrolloff=5
set sw=4 et
colorscheme desert
let mapleader=","
nnoremap <leader>w :w<CR>
```

- You can write `set`, `colorscheme`, the `map` family (`nnoremap` and so on) and `let mapleader` lines. Values that belong to each open document (such as `fileformat`), whether to remember the window (`restorewindow`) and commands such as `w` and `q` cannot be written. `setlocal` is read as `set` (it does not make a value for one file).
- The file is read once at start, after the first screen appears and before any key you type. Changing the file with another program while NeNe Nib is running takes effect at the next start.
- Lines with mistakes are skipped and the other lines take effect. The status bar shows the number of the first line with a mistake, the reason (with a close name when there is one) and how many other lines were skipped.
- The encoding is UTF-8 (a BOM is fine; CRLF and LF line ends are both fine). The size limit is 64 KiB.
- "Open Customization" in the F1 list opens the `.nibrc` in effect. When there is none, it opens a template with a short explanation and examples, named after the `.nibrc` in your user folder (the file is created when you save).
- While `.nibrc` is open, lines with mistakes get a wavy underline and the status bar shows how many errors and warnings there are. Put the caret on an underline to see the reason. F8 / Shift+F8 (Vim's `]d` `[d`) move to the next or previous mistake. After you type, the file is checked again a moment after you stop.
- When you save the `.nibrc` in effect inside NeNe Nib, it takes effect at once, without a restart, and is saved to `settings.v9` too. While a line has a mistake the file is not saved: the caret moves to the first mistake and the status bar shows the line numbers and the reason (warnings alone do not stop the save). You can always save it under another name.
- When you change a setting with `:set`, `:map` or the Settings panel and `.nibrc` has a line for it, the value on that line is rewritten too. Comments and other lines stay as they are, and no line is added for a setting that has none. Values changed for one file with `:setlocal` are not written. If the line cannot be rewritten, its number is shown (the next start goes back to the value in `.nibrc`).
- In the Settings panel, a setting that a line in `.nibrc` sets has a small tag such as `.nibrc:12` next to its name. Click the tag to open that line.
- `:unmap` does not remove a mapping that a line in `.nibrc` sets. Delete the line whose number is shown.
- When you close the tab or the window with mistakes left, choose "Go Back and Fix" or "Discard Changes and Close".
- Starting NeNe Nib writes neither `settings.v9` nor `.nibrc`. When you change a setting later with `:set` or the Settings panel, the values in effect at that moment (including the ones `.nibrc` layered) are saved to `settings.v9`.

## Going further: Use settings files from older versions

- If there is no `settings.v9`, Nib reads the settings file of an older version, in this order: `settings.v8` from 1.4.0, then `settings.v7` from 1.3.0, then `settings.v6` from 1.2.0, then `settings.v5` from 1.1.0, then `settings.v4` from 1.0.0. It does not rewrite the older file it read, and it creates `settings.v9` the first time you change a setting. In that case the four invisible character marks (line breaks, Tabs, ideographic spaces and spaces) start on, on, on and "line end only" (when the file read is `settings.v6` or older), the Vim indent, `whichwrap` and clipboard settings start at `shiftwidth=8`, spaces off, `smartindent` off, `whichwrap=b,s` and the Windows clipboard **on** (when the file read is `settings.v7` or older), and the Tab width and the answer to the first question of Vim mode start at 8 and "not asked yet" (Nib asks the next time you switch to Vim mode).
- If you change settings in 1.4.0 after `settings.v9` has been created, the change goes into `settings.v8` and does not reach 1.5.0. The same is true the other way around, and likewise between 1.3.0 and the later versions, between 1.2.0 and the later versions, and between 1.1.0 and the later versions.
- The settings file can be up to 16 KiB.
- If the settings file is broken, Nib shows a message and starts with the settings left unchanged, and it does not save settings until you fix the file and restart.
- Key mappings you create with `:map` in Vim mode are also saved in `settings.v9`.

Next: [Large files and encodings](09-large-files-and-encodings.md) covers how Nib handles large files and encodings such as Shift_JIS.
