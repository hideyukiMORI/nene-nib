# Files and projects

In NeNe Nib, each file you open becomes a tab in the title bar. This chapter describes how to work with tabs, how to find and open files with `Ctrl+P`, how to open a folder and work with a whole project (a folder that holds a set of related files), and how to split the text area into two panes.

> If you do not know where the file you want is, press `Ctrl+P` first. The open tabs, bookmarks, recently closed files, and the files in the same folder as the current file appear together in one list.

## Use tabs

Tabs appear in the title bar at the top of the window.

| To do this | Do this | What happens |
|---|---|---|
| Open a new tab | `Ctrl+T` (also `Ctrl+N` in Basic mode), or `+` on the tab strip | An empty **Untitled** tab opens. |
| Switch tabs | Click a tab | Switches to the document in that tab. |
| Change the order of tabs | Drag a tab sideways | *new in 1.5.0* The tab swaps places each time the pointer passes the middle of the next tab, and stays where you release it. Press `Esc` during the drag to put it back. When the tabs do not fit on the strip, drag past the end of the strip to scroll it. The order you last used them in (`Ctrl+Tab`) does not change. |
| Switch in the order you last used them | `Ctrl+Tab` (`Ctrl+Shift+Tab` for the reverse order) | Each time you press `Tab` while holding down `Ctrl`, Nib moves to the next tab in the order you last used them. The tab is chosen when you release `Ctrl`. |
| Close a tab | `Ctrl+F4` (also `Ctrl+W` in Basic mode), the × on the tab, or middle-click the tab | Closes that tab. |
| Choose from the list of tabs | `∨`, which appears when the tabs do not fit on the strip | A list of the open tabs appears. |
| See where a file is | Point to the tab | After a moment, the full path of the file appears in small text below the tab. A long path is shortened in the middle with "…". |

<!-- Screenshot: the tab strip and the small full-path display (to be added) -->

### Use the tab right-click menu

Right-click a tab (or the × on it) to open the following menu. It is the same in Basic mode and Vim mode.

| Item | What happens |
|---|---|
| **Reveal in File Explorer** | Opens the folder in Windows File Explorer with that file selected. |
| **Copy Path** | Copies the full path of the file to the clipboard. |
| **Copy File Name** | Copies the file name to the clipboard. |
| **Save** | Saves changes to the file in that tab. |
| **Save As** | Saves the document in that tab with another name. |
| **Save All** | Saves every named tab with unsaved changes, without switching tabs (the same as `:wa` in Vim mode). It works on every tab, whichever tab you open the menu on. *new in 1.5.0* |
| **Close Tab** | Closes that tab. |
| **Close Other Tabs** | Closes every tab except that one. |
| **Close Tabs to the Right** | Closes the tabs to the right of that tab. |

- An **Untitled** tab has no path, so **Reveal in File Explorer**, **Copy Path**, and **Copy File Name** are dimmed and cannot be chosen.
- When you close several tabs at once, Nib asks whether to save each tab that has unsaved changes. If you choose **Cancel**, Nib stops closing tabs.
- You cannot open this menu from the keyboard (`Shift+F10` and the Menu key open the right-click menu of the text). **Reveal in File Explorer**, **Copy Path**, **Copy File Name**, **Close Other Tabs**, and **Close Tabs to the Right** can also be run on the current tab from **All Commands** (`F1`). **Save All** is in **All Commands** (`F1`) too (it has no key).

### Tabs when you start Nib again

When you start Nib without specifying a file, the tabs from your last session (saved files only) are restored, with their order, the tab you were viewing, and the caret and scroll positions. For details, see the [Installing and first start](01-install.md) chapter.

### Start with the name of a new file *new in 1.5.0*

Start Nib with the name of a file that does not exist yet, as in `NeNeNib.exe new.txt`, and an empty tab with that name opens. The file is created when you save. If you close the tab without saving, nothing is left behind. If the folder does not exist or the name cannot be used for a file, Nib tells you that it could not open it.

### Files changed by another app *new in 1.4.0*

If another app changes or deletes a file you have open, Nib asks before it saves (the same for `Ctrl+S`, `:w`, `ZZ` and Save when closing). It never silently overwrites the other changes or silently recreates a deleted file.

| What happened to the file | What you can choose |
|---|---|
| Changed after you opened it | Save As... (default), Overwrite, Reload the Outside Version, Cancel |
| Deleted or renamed | Recreate It Where It Was (default), Save As..., Cancel |
| *new in 1.5.0* Created first, with the same name as your new file that is not saved yet | Save As... (default), Overwrite, Reload the Outside Version, Cancel |

- Reload the Outside Version gives you what the file holds now. `Ctrl+Z` (`u` in Vim mode) brings back your own text from before the reload.
- When the question comes from Save while closing a tab or the window, Reload the Outside Version is not offered.
- To reload yourself, choose Reload in the `F1` list, or type `:e!` in Vim mode. If there are unsaved changes, Nib first asks whether to discard them.
- To overwrite without being asked, type `:w!` (or `:wq!`, `:x!`, `:up!`) in Vim mode.
- *new in 1.5.0* Nib also checks when you come back to its window from another app. A tab with no unsaved changes is reloaded without asking, with a one-line notice (`Ctrl+Z` or `u` brings the old text back). A tab with unsaved changes keeps its text, shows `△` before its title and a one-line notice (saving then asks as in the table above). The tab of a deleted file has its title struck through.
- *new in 1.5.0* Other tabs are compared when you switch to them. If only the date changed and the text is the same, Nib says nothing.
- *new in 1.5.0* To check yourself, choose **Check for Outside Changes** in the `F1` list, or type `:checktime` in Vim mode.
- *new in 1.5.0* `:set noautoread` (**Reload Outside Changes** in the settings drawer) turns off the reload without asking. Saving still asks.
- Nib does not watch the files yet while its window is in the background.
- Files larger than 64 MiB cannot be reloaded yet; Nib shows a one-line notice instead.
- A document restored from autosave after a crash is not checked yet; its first save overwrites without asking (a later version will check it).
- If `:wq`, `:x` or `ZZ` asks and you choose Overwrite, Nib saves but keeps the tab open. Close it again.

### Save a file opened through a symbolic link *new in 1.5.0*

When you open a symbolic link (a name that points to a file somewhere else) and save, Nib writes to the file the link points to. The link stays a link.

- If that file is gone but its folder exists, Nib creates the file there. If the folder is gone too, the file cannot be saved.
- Saving breaks a hard link (a second name for the same file): the other name keeps the old contents.

## Find files and tabs with `Ctrl+P`

Press `Ctrl+P` to open **Files and Tabs**. The input box is empty, and the following appear together in one list.

- Open tabs
- Bookmarks
- Recently closed files
- Files in the same folder as the current file

<!-- Screenshot: Files and Tabs (Ctrl+P) and the preview area on the right (to be added) -->

When you type part of a file name, fuzzy search narrows the candidates: a name matches if it contains the characters you typed in order, even if they are not next to each other. If nothing is found by file name, Nib also searches folder names.

| To do this | Do this | What happens |
|---|---|---|
| Choose a candidate | `↑` / `↓` | Moves the selection. |
| Open | `Enter` | Opens the selected file. If it is an open tab, Nib switches to that tab. |
| Close | `Esc` | Closes the list. |
| Change where the preview area appears | `Ctrl+Shift+P` while the list is open | The preview area switches in this order: right, below, off. |

- The contents of the selected candidate appear in the preview area to the right of the list. If the window is not wide enough, the preview appears below the list. The layout you choose stays the same the next time you start Nib.
- For an open tab, the preview shows its contents, including unsaved changes. For a file that is not open, Nib reads and shows up to 16 MiB. Files that are in the cloud, such as OneDrive, and are not yet on this PC are not downloaded for the preview.
- Right after the list opens, the input method (IME) is off. To type with it, turn it on before you type.

### Filter with a prefix

Type one symbol at the start of the input box to show only one kind of item.

| Prefix | What appears |
|---|---|
| `#` | Open tabs |
| `*` | Bookmarks |
| `@` | Recently closed files |
| `/` | Files in the same folder as the current file |
| `!` | Full-text search of the project (see [Search the whole project](#search-the-whole-project) below) |
| `:` | Settings commands (described in the [Settings](08-settings.md) chapter) |
| `?` | **All Commands** (the same as `F1`) |
| `'` | Vim marks of the current document (the same as `:marks`) |

`^`, `&`, and `%` are language server lists. They are described in the [Language servers](06-language-servers.md) chapter.

## Reopen recently closed files and bookmarks

### Recently closed files

Nib keeps up to 100 recently closed files. They appear in **Files and Tabs** (`Ctrl+P`), and you can show only them with `@`. Up to 10 of them also appear under **Recent Files** on the start screen.

If a recently closed file no longer exists, Nib shows a one-line message and removes it from the list.

### Bookmarks

If you bookmark files you open often, you can bring them up quickly with `*` in `Ctrl+P`.

| To do this | Do this | What happens |
|---|---|---|
| Add or remove a bookmark for the current file | `Ctrl+D` in Basic mode, `Ctrl+Shift+D` in Vim mode | "Bookmark added" or "Bookmark removed" appears. |
| Add or remove a bookmark for a file in the list | Select a candidate in **Files and Tabs** (`Ctrl+P`) and press the same key | Adds or removes the bookmark for the selected file without opening it. |

- You can bookmark only saved files. In an **Untitled** tab, "Choose a saved file" appears; save the file first.
- You can add up to 1,024 bookmarks.
- If you move or delete a bookmarked file, the bookmark stays. When you no longer need it, select it with `*` in **Files and Tabs** and remove it with the same key.
- Up to 10 bookmarks also appear under **Bookmarks** on the start screen.
- In Vim mode, `Ctrl+D` keeps its Vim function of moving half a screen.

## Open a folder (the project root)

In Nib, you choose a project folder as the root: the top folder for the Explorer and for full-text search. The Explorer is the file tree pane on the left side of the screen. It is not the same as Windows File Explorer.

| To do this | Do this | What happens |
|---|---|---|
| Open a folder | `Ctrl+Shift+R`, **Open Folder** on the start screen, or **Choose Root Folder** in **All Commands** (`F1`) | A dialog box for choosing a folder appears. The folder you choose becomes the root, and the Explorer appears on the left. |
| Make the current file's folder the root | `:set root=.` | The folder of the current document becomes the root. |
| Specify a folder by path | `:set root=` followed by the folder path | That folder becomes the root. |

- You can also use settings commands by pressing `Ctrl+P` and typing them after `:`.
- The root you choose is saved in the settings and stays the same the next time you start Nib.
- The folder dialog box also shows the installed WSL (Windows Subsystem for Linux) distributions, at the location `\\wsl.localhost\<name>`.
- To keep a root you use often, choose **Bookmark Current Folder** in **All Commands** (`F1`). It appears at the top of `*` in **Files and Tabs** (`Ctrl+P`) as a **Folder**; choosing it makes that folder the root (the open tabs stay as they are). To remove it, select it in the list and press `Ctrl+D` (`Ctrl+Shift+D` in Vim mode).
- If a bookmarked folder cannot be found, "Folder not found" appears and the root does not change. The bookmark stays.

## Use the Explorer

The Explorer is the pane to the left of the text that shows the folders and files under the root in a tree. It is hidden by default.

<!-- Screenshot: the Explorer on the left and a preview tab in italics (to be added) -->

| To do this | Do this | What happens |
|---|---|---|
| Show or hide it | `Ctrl+Shift+E` (or `:set explorer` / `:set noexplorer`) | If it is hidden, Nib shows it and moves focus to the Explorer. If it is shown and focus is in the Explorer, Nib hides it. If it is shown and focus is in the text, Nib only moves focus to the Explorer. |
| Open a file | Click the file's row | Opens the file. Focus stays in the Explorer, so you can keep looking at other files with `↑` / `↓`. |
| Open a file and move to the text | Double-click the file's row, or press `Enter` | Opens the file and moves focus to the text. |
| Expand or collapse a folder | Click the folder's row | Shows or hides the contents of the folder. |
| Change the pane width | Drag the border between the pane and the text | The width changes. Double-click the border to restore the original width. Press `Esc` while dragging to go back to the width before the drag. The width you set stays the same the next time you start Nib. |

While focus is in the Explorer, you can use the following keys. They are the same in both modes.

| Press | What happens |
|---|---|
| `↓` / `↑` (or `j` / `k`) | Moves the selected row. |
| `→` (or `l`) | Expands a folder. |
| `←` (or `h`) | Collapses a folder. On a collapsed folder or a file, moves to the folder above it. |
| `Enter` | For a file, opens it and moves focus to the text. For a folder, expands it. |
| `Esc` | Returns focus to the text and keeps the pane shown. |
| `Home` (or `gg`) | Moves to the top row. |
| `End` (or `G`) | Moves to the bottom row. |
| `PageUp` / `PageDown` | Moves up or down by the pane's height. |
| `/` / `?` | Shows an input line at the bottom. As you type part of a name, the selection moves to a matching row (the case of ASCII letters A–Z is ignored). `Enter` confirms; `Esc` goes back to the row you started on. `/` searches down and `?` searches up. |
| `n` / `N` | Moves to the next or previous row matching the last search. At the end, it continues from the other end. |
| `R` | Reads the open folders again (same as **Refresh Explorer** in the `F1` list). |
| `a` | Creates a new file (see "Create, rename and recycle files and folders" below). |
| `A` (`Shift+A`) | Creates a new folder. |
| `r`, `F2` | Renames the file or folder on the selected row. |
| `d`, `Delete` | Moves the file or folder on the selected row to the Recycle Bin. |

Only the names of the rows you can see are searched. The contents of collapsed folders are not. When no row matches, the selection stays and Nib shows "No visible row matches "…"".

### Create, rename and recycle files and folders

Use the keys above while you are in the Explorer, the right-click menu of a row, or **New File**, **New Folder**, **Rename File**, **Move to Recycle Bin** and **Open Explorer Row** in the `F1` list. They work the same in both modes.

- **Right-click menu**: right-clicking a row selects it and shows **Open Explorer Row**, **New File**, **New Folder**, **Rename File** and **Move to Recycle Bin**. Right-clicking below the rows clears the selection and offers only the two new items (created in the root). While you are in the Explorer, the Menu key and `Shift+F10` open the menu for the selected row.

- **Create**: `New file: ` or `New folder: ` appears on the bottom line. Type a name and press `Enter` to create it, or `Esc` to cancel. If the selected row is a folder, the new item goes inside it; if it is a file, next to it. With no row selected, it goes in the root, or in the folder of the current document if there is no root. A new file opens right away.
- **Rename**: `New name: ` appears with the current name. Edit it and press `Enter`. Open tabs follow the new name and keep their unsaved text and undo history.
- **Move to the Recycle Bin**: `Move "name" to the Recycle Bin? (y/n)` appears. Press `y` to move it, or `n` or `Esc` to cancel. A folder goes with everything in it. Tabs of the removed files close if they are saved; unsaved tabs stay open (you are asked when you save them). If every tab closes, one untitled tab remains. Restore items from the Windows Recycle Bin.
- Names cannot contain `\ / : * ? " < > |`. Names reserved by Windows such as `CON` and `NUL`, and names ending in a dot or space, are refused. If the name already exists, `"name" already exists` appears and nothing changes.
- Afterwards the folder is read again and the new or renamed row is selected.
- Items in places without a Recycle Bin (such as network drives) are never deleted permanently; a line tells you they were not moved.

### Refreshing the folders

The Explorer reads the open folders again at the following times. The open folders, the selected row and the scroll position stay as they were, and rows for new files appear. Collapsed folders and folders you have never opened are not read.

- When you save a new file in Nib (Save As, saving an untitled document, `:w filename`, `:saveas`). Only the folder you saved into is read again, and only when it is open. Saving over the same file does not refresh.
- When you come back to the Nib window from another app.
- When you press `R` in the Explorer, or choose **Refresh Explorer** in the `F1` list (in both modes; there is no shortcut key, because `F5` inserts the date and time).

If you save a new file while the Explorer is hidden, the Explorer reads the folders once when you show it again. A folder that cannot be read again keeps its previous rows. A notice appears only when you refresh with `R` or **Refresh Explorer**, and a folder that could not be read is not read again when you come back to the window.

### Preview tabs

A tab you open with a single click in the Explorer shows its name in italics. This is a "preview tab": when you click another file next, Nib replaces the contents of the same tab instead of adding a new tab. You can look through files one after another without piling up tabs.

A preview tab becomes a regular tab when you do any of the following:

- Edit the text
- Save
- Double-click in the Explorer, or press `Enter`
- Double-click the tab name

Tabs you open with `Ctrl+P`, `Ctrl+O`, or drag and drop are always regular tabs. Preview tabs are not the same as the Markdown preview ([next chapter](05-markdown.md)).

### How the Explorer looks

- Each file row has a small dot in the color of the file's language.
- A file with unsaved changes has a colored circle.
- Hidden files also appear, in a lighter color.

## Search the whole project

You can search for text in all the files under the root.

1. Press `Ctrl+Shift+F` (it works in both modes; **Search in project** in **All Commands** does the same). **Files and Tabs** opens with `!` already at the start.
2. Type the text to find. Nib searches again each time you type, and the matching lines are added to the list. While it searches, "Searching…" appears with the number of files searched so far.
3. Select a line with `↑` / `↓` and press `Enter`. That file opens, and the caret moves to the line and column of the match.

<!-- Screenshot: the list while searching with Ctrl+Shift+F (to be added) -->

- Nib searches under the Explorer root. If you have not chosen a root, it searches under the folder of the current document. If there is neither, "Nothing to search. Choose a root or search from a saved document" appears.
- The text you type is searched for exactly as typed, and the search is not case-sensitive. If you start with `/`, the text is searched as a pattern written the same way as a Vim search.
- For each line, only the first match is shown. The search stops when 1,000 matches have been found.
- Lines that are not valid UTF-8 (such as lines in a Shift_JIS file) cannot be searched. To search inside a Shift_JIS file, open the file and search with `Ctrl+F`. Searching inside an open document works for Shift_JIS files too.

## Split the text area into panes

You can split the text area into two panes to view distant parts of the same document, or two documents, side by side.

| To do this | Do this | What happens |
|---|---|---|
| Split left and right | `Ctrl+\` | Splits the text area into two side-by-side panes that both show the same document. |
| Split top and bottom | `Ctrl+Shift+\` | Splits the text area into two stacked panes that both show the same document. |
| Move to the other pane | `F6`, or click the pane | Switches the pane you are working in. |
| Close a pane | `Ctrl+Shift+F4` | Closes the current pane and goes back to one pane. The document is not closed. |
| Resize the panes | Drag the border between the panes | The border moves. Double-click it to make the panes the same size again. Press `Esc` while dragging to go back. |

- You can have up to two panes.
- *new in 1.4.0* The pane you are working in has a line along its top edge (in the theme's highlight color, which by default is orange in light mode and amber in dark mode), and the other text pane is slightly dimmed (a preview pane is not dimmed). While you are typing in the explorer, `Ctrl+P`, or another panel, the line goes away.
- Switching tabs, new tabs, opening files, and `Ctrl+P` apply to the pane you are working in.
- You can also resize the panes with **Enlarge Pane**, **Shrink Pane**, and **Equalize Panes** in **All Commands** (`F1`). You can change how far one step moves with the **Pane Resize Step** setting (default: 5).
- The split and the pane sizes last until you close the window. At the next start, Nib goes back to one pane.

## In Vim mode

In Vim mode, besides the keys above, you can do the same things with the same commands as in Vim. For details, see the [Vim editing](03-vim.md) chapter.

| To do this | Vim command |
|---|---|
| Move between tabs | `gt` / `gT`, `:tabnext` / `:tabprevious` |
| Open or close a tab | `:tabnew` / `:tabclose` |
| See the open tabs in a list | `:tabs`, `:ls` / `:files` / `:buffers`, `:b` (type more after it, as in `:b memo`, to narrow the list) |
| Open the file list | `:e` (the same list as **Files and Tabs**). *new in 1.5.0* Give `:e name` the name of a file that does not exist yet, and a **New file** row appears at the end of the list. Choose it to open an empty tab with that name |
| Search the whole project | `:grep` followed by the text to find |
| Split, move between, or close panes | `Ctrl+W` `s`, `Ctrl+W` `v`, `Ctrl+W` `w`, `Ctrl+W` `c`, `Ctrl+W` `o`, `:only`, and so on; *new in 1.4.0* `:split [name]`, `:vsplit [name]`, `:new`, `:vnew`, `:close`, `Ctrl+W` `n` (split and open a new tab), `Ctrl+W` `x` (exchange the two panes), `Ctrl+W` `Ctrl+O` `Ctrl+X`; *new in 1.5.0* you can keep `Ctrl` held for the second key (`Ctrl+W` `Ctrl+S` splits, `Ctrl+W` `Ctrl+H` moves, and so on; `Ctrl+W` `Ctrl+C` only cancels). With one pane, `:close` and `Ctrl+W` `c` close the tab; on the last tab they report `E444` and close nothing |
| Start a new file from its name | *new in 1.5.0* Give `:tabedit name`, `:tabnew name`, `:split name`, `:vsplit name`, `:new name`, or `:vnew name` the name of a file that does not exist yet, and an empty tab with that name opens. The file is created when you save with `:w` or `Ctrl+S`. If you close the tab without saving, nothing is left behind. If the folder does not exist or the name cannot be used for a file, Nib tells you instead of opening it |
| Resize the panes | `Ctrl+W` `>`, `Ctrl+W` `<`, `Ctrl+W` `+`, `Ctrl+W` `-`, `Ctrl+W` `=`, `:resize` / `:vertical resize` |

## Not available yet

- You cannot yet rearrange tabs by dragging them.
- The position and size of the window are not kept for the next start.
- If another app changes the contents of a folder while the Nib window stays in front, the Explorer does not show the change. It shows it when you come back to the window or press `R`.
- The taskbar jump list (the list that appears when you right-click the taskbar icon) does not yet show recently closed files and bookmarks.

## Going further: Limits of the lists and search

| Item | Limit or rule |
|---|---|
| Files in the same folder in **Files and Tabs** | When 8,192 files have been read, a message appears until you close the list (see also the list below). |
| The **Files and Tabs** preview area | For files that are not open, Nib reads up to 16 MiB. For larger files and files that are not text, a message says the file is not previewed. |
| Recently closed files | Up to 100 files. Stored in `%LOCALAPPDATA%\NeNeNib\history.v1`. |
| Bookmarks | Up to 1,024. Stored in `%LOCALAPPDATA%\NeNeNib\bookmarks.v1`. |
| Explorer | Shows up to 2,000 items in one folder. A folder that cannot be read shows "(unreadable)". |
| What full-text search of the project skips | Hidden folders; the `.git`, `node_modules`, `build`, and `out` folders; junctions and symbolic links to folders (both are mechanisms, similar to shortcuts, that point to a folder in another location); files larger than 16 MiB; files that have a NUL (a character whose value is 0) in their first 8 KiB |
| Number of results in full-text search of the project | One per line, up to 1,000 in total |
| One step of pane resizing | 1 to 40, set with the **Pane Resize Step** setting (see also the list below). |

- Files in the same folder in **Files and Tabs** do not include hidden files, system files, or files of kinds known not to be text. Files with no extension and files with unknown extensions do appear.
- If reading or writing the bookmarks fails, Nib keeps the previous list and shows a one-line message.
- You can also change one step of pane resizing with `:set paneresizestep=`.
- In Vim mode, `Ctrl+W` `>`, `<`, `+`, and `-` without a count move the border by one character (or one line), as in Vim. With `:set paneresizestepvim`, they follow **Pane Resize Step**.

Next: [Markdown and preview](05-markdown.md) covers how to view a Markdown document in its formatted form.
