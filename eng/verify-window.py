"""Interactive Windows verification of the window slices, separate from the unit tests (QLT-013).

Starts build/NeNeNib.exe with an isolated environment, finds its window by class name, records the
geometry and DPI, asks the window procedure where the caption and the close button are, reads the
composed pixels back from the screen device context, drives the mode toggle and the editing keys
with posted messages, and closes the window with WM_CLOSE. It never moves the real pointer; the
IME, save, and Vim viewport modifier checks use foreground-acquired real keyboard input. Requires
an unlocked interactive Windows session with DWM running;
eng/check.ps1 and CI do not call it, because a gate must not need a display (QLT-013).

Posted messages cannot carry modifier state: GetKeyState only follows keys that really went through
the raw input queue, so Ctrl+A / C / X / V / Z / Y cannot be driven from here without real input.
Those live in the unit tests (Issue #7); the Vim viewport Ctrl-d/u/f/b checks use SendInput after
foreground acquisition. The remaining editing slice drives WM_CHAR, Enter, Backspace, Esc, PgUp,
PgDn and a posted click in the body, which need no modifier.

Issue #22 adds the Vim slice: the toggle enters NORMAL, `ihello<Esc>` types into the empty buffer,
`0x` removes the first character, `yyp` (Issue #43) puts the line below itself, and `uuu` puts the
buffer back. Every one of those keys arrives as WM_CHAR or as Esc, so the whole check runs on
posted messages too.

Issue #24 adds the first-paint record: ADR 0013 shows the window before the device is created,
so the client area carries nothing until the first frame (Mica was the backdrop there until #1488
took it away; ADR 0132 now draws that frame within about 10 ms). This script starts one more editor
with --measure, samples the centre of the client area every 10 ms until the body background
appears, and records the pixels it saw in between; a black or a white one is the ADR's rejection
condition, so it is an assertion here rather than a note.

Issue #28 adds the IME slice (ADR 0014): the open status of the editor's input context is
readable from outside through its default IME window, so "Vim NORMAL turns the IME off and INSERT
brings it back" is checked with posted messages alone. The composed text itself needs keystrokes
the IME can see, so that part generates real input after taking the foreground and records what it
found rather than failing when the session has no Japanese IME or refuses the foreground. The
machine is left with the IME open status it was found in.

Issue #11 adds the file slice: two temporary files (UTF-8 CRLF and Shift_JIS LF) are written under
out/window-verification, opened with the startup argument, and the drawn rows, the window title
and the two status items are read back. Ctrl+S is the one chord this script does try to drive with
SendInput, after bringing the window to the foreground; when the session refuses the foreground the
run records that instead of failing (ADR 0010). The unsaved confirmation on WM_CLOSE is answered
with IDNO, because the script types into the buffer before it closes the window. A startup argument
that names no file must say so in one line and then carry on with an empty 無題 buffer.

Issue #31 adds the title bar's own ground (D16): the band is the opaque title_bar token and the
active tab is the body ground, so both are read back as exact colours instead of as "the band
differs from the body behind the tint".

Issue #175 adds the tab stops (ADR 0045): a CRLF file with `a<Tab>b`, eight spaces and `b`,
`<Tab>c` and `ab<Tab>c` is opened from the command line, and the right edge of the ink of the first
two rows (and of the last two) must fall on the same pixel, because a Tab stops at eight spaces.
`--open <file> --capture <dir>` without `--keys` opens any file and saves opened.png alone.

Issue #771 adds `<C-S-Space>` to the --keys notation (D61): Ctrl+Shift+Space switches 通常 and Vim
in either mode, and --keys records in frames.json which toggle half wears the accent before and
after the keys (`toggle`), so `--keys "<C-S-Space>"` and `--vim --keys "<C-S-Space>"` show the
switch both ways. `<C-S-Space-held>` puts Space down twice under Ctrl+Shift (the second down is a
repeat): the toggle switches once, not back.

Issue #180 adds the macro recording indicator (ADR 0046 decision 8): in Vim NORMAL `qa` writes
`recording @a` beside the mode label and the stopping `q` takes it away (vimRecording.png).

Issue #239 adds the tab keys (ADR 0056 decision 10), in two launches of their own that `--tabs`
also runs alone. Ctrl+T twice gives three tabs with the third one active. Issue #248 (ADR 0058)
makes Ctrl+Tab walk the recently used order: Ctrl+Tab goes to the second tab and again back to the
third, Ctrl held over two Tabs reaches the first, and Ctrl+Shift+Tab walks that order backwards to
the second. Ctrl+F4 closes one, Ctrl+W closes one more in the ordinary
mode and nothing in the Vim mode, and Ctrl+T while the Vim `/` line is open adds no tab. The tab
count is read from the hit test (the right edge of the add button) and the active tab from the
tab_active face, both mirroring core::title_bar_layout. The second launch opens two files, types
into both and closes the window: the unsaved confirmation must show them in band order (the window
title names the file it asks about); the first is answered No and the second Cancel, so the window
stays. The chords need SendInput; a session that refuses the foreground is recorded, not failed.

Issue #253 adds the restore (ADR 0059), which `--restore` also runs alone: three files opened from
the command line, the second tab clicked and the caret put on line 3, and the window closed; a start
without arguments must show three tabs with the second active, its title and the current line on
row 3 (restoreBack.png), and a click on the third reads it (restoreThird.png); with the first file
deleted, a click on its tab leaves two tabs and a one-line notice (restoreMissing.png); a start with
one file argument shows that file alone (D24). These launches keep the profile's session.v2
(window_driver.start with keep_session) and use posted messages only.

Issue #546 adds the grid (ADR 0140 decisions 2 and 5), which `--grid` also runs alone: the 16 MiB
one-line document of measure-speed.py (out/speed/giant-line.txt, made and checked there) is opened
from the command line, the grid question is answered yes (window_driver.answer_question, a posted
IDYES), and the status bar must show the `grid` mark while every visible row is filled to the same
right edge (gridOpen.png). End, Home, the Vim toggle, j, k and a click in the third row follow
(gridEnd / gridHome / gridVimJ / gridClick.png; j and k do not move on a one-line document), then
`:set display=text` takes the mark away (gridText.png, the text layout of the whole line takes
seconds) and `:set display=grid` brings it back (gridBack.png). Posted messages only.

Issue #547 adds the text form of the same line (ADR 0139), which `--giant-text` also runs alone:
the question is answered no (a posted IDNO), the gutter must show the giant mark `»` in the accent
next to the line number and the whole 16 MiB line must sit on one screen row with nothing on the
row below (giantOpen.png). End puts the caret at the right side of the body (giantEnd.png), Home
brings back the opened picture (giantHome.png), 30 right arrows and three typed letters move and
change the row (giantRight / giantTyped.png), then the Vim toggle, `$`, `0` and `w` follow
(giantVimDollar / giantVimZero / giantVimW.png) with the block caret on the row each time. The
window is closed and the unsaved question answered no. Posted messages only.

Issue #706 adds the palette list (ADR 0150 decisions 2, 5 and 6), which `--palette` also runs alone:
Ctrl+P (real input) opens the palette and `:colorscheme ` lists the built-in schemes; the first row
is already the first scheme, so it is previewed on the body ground right of the panel as soon as the
palette opens (paletteOpen.png); Up on the first row wraps to the last row at the bottom of the window,
the bare command, which shows the saved scheme again (paletteWrapped.png), and three more Ups move the
selection three rows up without scrolling the window onto a scheme that is previewed in turn
(paletteUpThree.png); Esc closes the palette
and the body ground is the saved scheme again (paletteCancelled.png). Opened again, Ctrl+P on the
first row is the previous choice and keeps the palette open (paletteControlP.png), and Esc again
returns to the saved scheme (paletteClosed.png). Opened a third time, Enter on the first row
confirms it: the palette closes and the body ground stays the scheme previewed on opening
(paletteConfirmed.png). The selected row
is read from the selection face at the left of each row (core::palette_layout in DIPs).
Issue #683 adds the split (ADR 0148 decisions 6, 8 and 11), which `--split` also runs alone: three
lines are typed, Ctrl+backslash (sent as VK_OEM_5, the ¥ key) splits left and right (splitVertical.png: the
divider is panel_border, the rows away from the caret in the passive right pane are the left pane's
pixels under the veil with the ink at the same places, and only the left pane has the accent line
along its top edge, #2233), `a` is typed (splitTyped.png: the right pane changes too), F6 moves the
accent caret and the line to the right pane (splitSwitched.png), a click in the left pane brings
them back (splitClicked.png), Ctrl+Shift+F4
closes the operated left pane (splitClosed.png: no divider, the caret left in the right pane on the
third row remains) and Ctrl+Shift+backslash (sent as VK_OEM_102, the ろ key)
splits top and bottom (splitHorizontal.png); the Vim toggle shows the block in the top pane and the
hollow mark in the bottom one (splitVim.png). The virtual keys the JIS ¥ and ろ scan codes give in
the current keyboard layout are recorded beside. body_points splits the band like
core::pane_layouts, and --capture writes split-vertical-frames.json and
split-horizontal-frames.json whose regions (title, body0, body1, divider, status)
eng/compare-frames.py --regions reads. The chords need SendInput; a session that
refuses the foreground is recorded, not failed.
Issue #801 adds the Markdown preview (ADR 0155), which `--preview` runs alone with `--scheme dark`
or `--scheme light` (`:colorscheme ubuntu-aubergine` or `neutral-light` through Ctrl+P first):
tests/preview/sample.md is opened, Ctrl+Shift+M (sent with SendInput) opens the preview in the
right pane (previewOpened-<scheme>.png: the divider is drawn and the right band is painted),
`hello` is typed at the start of the text and the right band changes once the 200 ms tick has
asked for a new parse (previewUpdated-<scheme>.png), a click in the preview leaves the caret
where it was, a click on the first task check box toggles it once the tick has asked for the
edited body (previewTask-<scheme>.png, Issue #1101), Ctrl+Shift+M moves it to the whole body
(previewCycledFull-<scheme>.png, Issue #1354: the key cycles side, full and closed) and Ctrl+Shift+M
closes it again (previewClosed-<scheme>.png: no divider).
`--preview --scheme grid` opens one Markdown line of 20,000 characters, answers the grid question
with yes and opens the preview (previewGrid.png) for the anchor to be checked by eye.
Issue #1127 (#1046 N1a) adds the ordinary find prompt (ADR 0174), which `--find` runs alone: a
four-line file is opened, Ctrl+F (sent with SendInput) opens 検索: (find-prompt.png), `beta` is
typed and its matches are painted (find-typed.png), Enter and F3 move the caret with the prompt
kept (find-enter.png, find-f3.png: the 行 X, 桁 Y item changes) and Esc closes the prompt while the
matches stay painted (find-escape.png). #1046 N1b adds the replacement in the same run: Ctrl+H opens
検索: with `beta` (replace-prompt.png), Enter asks 置換後 (beta): (replace-with.png), `B` and Enter
replace the current match (replace-one.png), Ctrl+Enter replaces the rest at once (replace-all.png),
Esc closes the prompt (replace-escape.png) and Ctrl+S saves the replaced bytes before the close.
Issue #1145 adds the full preview (ADR 0155 の改訂 15〜17), which `--preview-full` runs alone:
tests/preview/sample.md is opened, `:preview full` through Ctrl+P draws the preview over the whole
body with no gutter (previewFull.png), a typed `x` shows the refusal in the status bar and leaves
the body unchanged (previewFullRefused.png), Ctrl+A paints the selection face under every block (previewFullSelected.png,
Issue #1052; Ctrl+C is not pressed because it would write the real clipboard), and Esc brings the
body back as it was (previewFullLeft.png).
Python standard library and ctypes only.
"""

from __future__ import annotations

import argparse
import ctypes as c
from ctypes import wintypes as w
import importlib.util
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import time
import winreg

# 窓の駆動（起動・検出・PostMessageW・確認ダイアログ・終了）は 1 本しかない（ADR 0011 の決定 7）。
from window_driver import (acknowledge_dialog, answer_question, api, ask_hit, await_dialog,
                           assert_uncovered, become_dpi_aware,
                           capture as capture_client, capture_png, click, close, covered_by,
                           dialog_text, dismiss_dialog, double_click, gdi, GWL_STYLE, HTCAPTION, HTCLOSE,
                           HWND_TOPMOST, IDCANCEL, IDNO, IDYES, parse_keys, press, press_chord, press_combination,
                           press_held_repeat, raise_window, rectangle, send_key_sequence,
                           send_keys, start, stop, tick_autosave,
                           SWP_NOMOVE_NOSIZE_SHOW, user, VK_BACK, VK_CONTROL, VK_ESCAPE, VK_F4,
                           VK_NEXT, VK_NIHONGO, VK_PRIOR, VK_RETURN, VK_S, VK_SHIFT, VK_SPACE,
                           VK_T, VK_TAB, VK_W, window_title, WINDOW_CLASS, WindowCovered,
                           write_png, write_text, WS_CAPTION, WS_POPUP, WS_THICKFRAME, WS_VISIBLE)

# 前後の画が変わったかの判定は比較の道具と同じ 1 本（Issue #131 の訂正 2）。
_spec = importlib.util.spec_from_file_location("compare_frames",
                                               Path(__file__).resolve().parent / "compare-frames.py")
compare_frames = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(compare_frames)
# 1 行 16 MiB の文書は速さの道具が作って SHA-256 で確かめる 1 本（ADR 0138 決定 1）。
_speed_spec = importlib.util.spec_from_file_location(
    "measure_speed", Path(__file__).resolve().parent / "measure-speed.py")
measure_speed = importlib.util.module_from_spec(_speed_spec)
_speed_spec.loader.exec_module(measure_speed)

imm = c.WinDLL("imm32", use_last_error=True)

api(gdi, "GetPixel", w.DWORD, w.HDC, c.c_int, c.c_int)
# IME の開閉は、その窓の既定 IME 窓に WM_IME_CONTROL を送れば外から読める（ADR 0014 の決定 5）。
api(user, "GetKeyboardLayout", c.c_ssize_t, w.DWORD)
api(imm, "ImmGetDefaultIMEWnd", w.HWND, w.HWND)
api(user, "IsIconic", w.BOOL, w.HWND)
api(user, "IsZoomed", w.BOOL, w.HWND)
api(user, "ShowWindow", w.BOOL, w.HWND, c.c_int)

CLR_INVALID = 0xFFFFFFFF
# ADR 0013: 窓は device の生成より前に見える。その間のクライアント領域には何も載らず（Mica は
# #1488 で外した）、黒か白が見えたら決定そのものが却下になるので、起動直後の画素の列をここに記録する。
FIRST_PAINT_SAMPLES = 150
FIRST_PAINT_INTERVAL = 0.01
# ADR 0132: 差し替えの標本は子窓が消えた後に 5 つまで読み、最長 3 秒で打ち切る。
ADOPTION_TAIL_SAMPLES = 5
ADOPTION_SECONDS = 3.0
# 最初の frame の後は平らな本文の背景を読むので、各 channel の差 2 までを同じ色と見る。
ADOPTION_STEP = 2
# 「1 段の差」。最初のフレームの本文背景とこれ以上離れた面が見えていたら数字を報告に残す。
FIRST_PAINT_STEP = 32
BLACK = [0, 0, 0]
WHITE = [255, 255, 255]
# src/core/BuiltinTheme.hpp の正本と同じ値。ここが食い違ったら、どちらかが間違っている。
# dark は OS が暗いモードのときの既定の alloy-core、light は neutral-light（D208・theme_for）。
PALETTE = {"light": (0xF4, 0xF5, 0xF7), "dark": (0x19, 0x15, 0x1B)}
# タブの帯は不透明の title_bar で塗り、アクティブなタブは本文の地と同じ tab_active（D16）。
TITLE_BAR = {"light": (0xE1, 0xE4, 0xE9), "dark": (0x10, 0x0E, 0x11)}
TAB_ACTIVE = {"light": (0xF4, 0xF5, 0xF7), "dark": (0x19, 0x15, 0x1B)}
ACCENTS = {"light": (0xE9, 0x54, 0x20), "dark": (0xE4, 0xAF, 0x55)}
TOGGLE = {"light": (0xDF, 0xE3, 0xE8), "dark": (0x37, 0x32, 0x36)}
CURRENT_LINE = {"light": (0xE6, 0xE8, 0xEC), "dark": (0x28, 0x23, 0x28)}
STATUS_BAND = {"light": (0xE9, 0xEB, 0xEF), "dark": (0x14, 0x11, 0x16)}
# src/core/TitleBarLayout.cpp / StatusBarLayout.cpp の DIP。同じ整数丸めで物理画素へ直す。
TITLE_BAR_DIPS = 40
CAPTION_BUTTON_DIPS = 46
# タブの左上と高さ（src/core/TitleBarLayout.cpp）と、題名までの左余白
# （src/ui/win32/Direct2DRenderer.cpp の tab_padding_left_dips）。面だけを読む点を出すのに要る。
TAB_LEFT_DIPS = 8
TAB_TOP_DIPS = 8
TAB_HEIGHT_DIPS = 32
TAB_PADDING_LEFT_DIPS = 14
# タブの並びの残り（src/core/TitleBarLayout.cpp の tab_gap_dips 以下）。本数の読み取りに要る。
TAB_GAP_DIPS = 2
TAB_MINIMUM_DIPS = 120
TAB_MAXIMUM_DIPS = 200
ADD_TAB_DIPS = 32
GRAB_DIPS = 40
# 鍵を送ってから窓が意図を適用して描き終えるまで待つ。
TAB_SETTLE_SECONDS = 0.5
STATUS_BAR_DIPS = 28
STATUS_PADDING_DIPS = 12
TOGGLE_PADDING_DIPS = 2
SEGMENT_WIDTH_DIPS = 44
SEGMENT_HEIGHT_DIPS = 20
STATUS_ITEM_GAP_DIPS = 16
# 右の 4 項目（行と桁・文字コード・改行・言語）の幅。src/core/StatusBarLayout.cpp の
# item_width_dips と同じ並び。文字コードは「UTF-8 BOM」「Shift_JIS」が入る 72 DIP（ADR 0010 の
# 決定 14）、言語は「javascript」「typescript」が入る 72 DIP（ADR 0154 の決定 6・#893）。
STATUS_ITEM_WIDTH_DIPS = (96, 72, 36, 72)
# 4 項目で `:` の入力欄の右端がこれに届かなければ言語の欄を畳む（CommandLayout.hpp の
# command_input_minimum_dip・StatusBarLayout.cpp の fitted_item_rects）。
COMMAND_INPUT_MINIMUM_DIPS = 96
# トグルの幅と、その右のモード名（通常 / NORMAL / INSERT）の幅。core::status_bar_layout と同じ。
TOGGLE_WIDTH_DIPS = TOGGLE_PADDING_DIPS * 3 + SEGMENT_WIDTH_DIPS * 2
MODE_LABEL_WIDTH_DIPS = 72
# src/core/BodyLayout.cpp の DIP。行の帯とキャレットの位置はここから同じ整数丸めで出す。
BODY_TOP_DIPS = 12
BODY_DEFAULT_POINTS = 13.5
BODY_GUTTER_DIPS = 56
# src/core/BodyLayout.cpp body_left_padding_dips: the text (and the caret) start this far right of the gutter.
BODY_LEFT_PADDING_DIPS = 8
TYPED_LINES = 200
PAGE_KEYS = 30
# IME（ADR 0014）。ime トークンは src/core/BuiltinTheme.hpp の正本と同じ値。
IME_TOKEN = {"light": (0x5E, 0x27, 0x50), "dark": (0xF0, 0xDB, 0xBB)}
WM_IME_CONTROL = 0x0283
IMC_GETOPENSTATUS = 0x0005
IMC_SETOPENSTATUS = 0x0006
JAPANESE_LANGUAGE = 0x0411
# IME が鍵を食べて変換文字列を作るまで待つ。押した鍵は 7 つで、描画は WM_PAINT に畳まれる。
IME_SETTLE_SECONDS = 1.5


def expected_appearance() -> str:
    """The same AppsUseLightTheme value that src/adapters/win32 reads."""
    key = r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, key) as handle:
            value, kind = winreg.QueryValueEx(handle, "AppsUseLightTheme")
    except OSError:
        return "dark"
    if kind != winreg.REG_DWORD:
        return "dark"
    return "dark" if value == 0 else "light"


# 配色を選ばずに起こした窓の accent（明暗で違う・D208）。配色を名前で選んだ窓は ACCENTS を引く。
ACCENT = ACCENTS[expected_appearance()]


def capture(window, width: int, height: int, region: tuple | None = None) -> bytes:
    """window_driver.capture (the one read-back path), checked against the size the caller measured.

    region: the client box the caller reads; only its points are checked for a cover (Issue #938).
    """
    captured_width, captured_height, pixels = capture_client(window, region)
    assert (captured_width, captured_height) == (width, height), "the client area changed size"
    return pixels


def snapshot(frames: Path | None, window, name: str) -> None:
    """--capture: save the client area after a section as <dir>/<name>.png (Issue #131)."""
    if frames is not None:
        capture_png(window, frames / f"{name}.png")


def pixel(pixels: bytes, width: int, x: int, y: int) -> list[int]:
    start_index = (y * width + x) * 4
    blue, green, red = pixels[start_index:start_index + 3]
    return [red, green, blue]


def write_bitmap(path: Path, pixels: bytes, width: int, height: int) -> None:
    rows = [pixels[y * width * 4:(y + 1) * width * 4] for y in range(height)]
    body = b"".join(reversed(rows))
    header = struct.pack("<2sIHHI", b"BM", 14 + 40 + len(body), 0, 0, 14 + 40)
    info = struct.pack("<IiiHHIIiiII", 40, width, height, 1, 32, 0, len(body), 0, 0, 0, 0)
    path.write_bytes(header + info + body)


def to_pixels(dips: int, dpi: int) -> int:
    """The same integer rounding as core::to_pixels (src/core/DevicePixels.hpp)."""
    return (dips * dpi + 48) // 96


def toggle_points(width: int, height: int, dpi: int) -> dict:
    """The centres of the two toggle halves, mirroring core::status_bar_layout."""
    band = to_pixels(STATUS_BAR_DIPS, dpi)
    padding = to_pixels(TOGGLE_PADDING_DIPS, dpi)
    segment = to_pixels(SEGMENT_WIDTH_DIPS, dpi)
    segment_height = to_pixels(SEGMENT_HEIGHT_DIPS, dpi)
    band_top = max(height - band, 0)
    box_height = segment_height + padding * 2
    box_top = band_top + ((height - band_top) - box_height) // 2
    left = to_pixels(STATUS_PADDING_DIPS, dpi)
    ordinary_left = left + padding
    vim_left = ordinary_left + segment + padding
    middle = box_top + padding + segment_height // 2
    return {
        "ordinary": [ordinary_left + segment // 2, middle],
        "vim": [vim_left + segment // 2, middle],
        "vimGround": [vim_left + to_pixels(5, dpi), middle],
        "ordinaryGround": [ordinary_left + to_pixels(5, dpi), middle],
    }


def accented_half(pixels: bytes, width: int, toggle: dict) -> str | None:
    """Which half of the 通常 | Vim toggle wears the accent (Issue #771), or None for neither."""
    halves = {"ordinary": toggle["ordinaryGround"], "vim": toggle["vimGround"]}
    accented = [name for name, point in halves.items()
                if pixel(pixels, width, point[0], point[1]) == list(ACCENT)]
    return accented[0] if len(accented) == 1 else None


def active_tab_point(dpi: int) -> list:
    """A point inside the active tab's fill, mirroring core::tab_rect and draw_tab.

    It sits half way into the title's left padding and at half the tab's height, so it is clear of
    the rounded corner, of the glyphs and of the accent underline along the bottom.
    """
    padding = to_pixels(TAB_PADDING_LEFT_DIPS, dpi)
    return [to_pixels(TAB_LEFT_DIPS, dpi) + padding // 2,
            to_pixels(TAB_TOP_DIPS, dpi) + to_pixels(TAB_HEIGHT_DIPS, dpi) // 2]


def write_documents(output: Path) -> dict:
    """Two files the editor must open from the command line: UTF-8 CRLF and Shift_JIS LF."""
    folder = output / "documents"
    folder.mkdir(parents=True, exist_ok=True)
    utf8 = folder / "utf8-crlf.txt"
    utf8.write_bytes("一行目\r\n二行目\r\n三行目".encode("utf-8"))
    shift_jis = folder / "sjis-lf.txt"
    shift_jis.write_bytes("日本語\n二行目".encode("cp932"))
    return {"utf8": utf8, "shiftJis": shift_jis}


def write_tab_document(output: Path) -> Path:
    """Four rows whose last glyph must line up in pairs when a Tab is eight spaces (ADR 0045)."""
    folder = output / "documents"
    folder.mkdir(parents=True, exist_ok=True)
    tabs = folder / "tabs-crlf.txt"
    tabs.write_bytes("a\tb\r\n        b\r\n\tc\r\nab\tc".encode("utf-8"))
    return tabs


def ink_right(pixels: bytes, width: int, box: tuple, grounds: list) -> int:
    """The rightmost column inside a box that holds ink, or -1 when the box is empty."""
    left, top, right, bottom = box
    for x in range(right - 1, left - 1, -1):
        if any(pixel(pixels, width, x, y) not in grounds for y in range(top, bottom)):
            return x
    return -1


def verify_tab_stops(executable: Path, environment: dict, appearance: str, output: Path,
                     frames: Path | None) -> dict:
    """Issue #175: `a<Tab>b` puts `b` where eight spaces put it, and `ab<Tab>c` matches `<Tab>c`."""
    path = write_tab_document(output)
    process, window, _ = start(executable, environment, [str(path)])
    try:
        assert user.SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE_NOSIZE_SHOW)
        time.sleep(0.6)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        dpi = user.GetDpiForWindow(window)
        body = body_points(width, height, dpi)
        grounds = [list(PALETTE[appearance]), list(CURRENT_LINE[appearance]), list(ACCENT)]
        pixels = capture(window, width, height)
        if frames is not None:
            write_png(frames / "tabStops.png", width, height, pixels)
        left = body["gutter"] + to_pixels(4, dpi)
        rows = [ink_right(pixels, width, (left, top, width - to_pixels(8, dpi),
                                          top + body["lineHeight"]), grounds)
                for top in (body["firstRowTop"] + body["lineHeight"] * index
                            for index in range(4))]
        measured = {"file": path.name, "rightInk": rows, "dpi": dpi}
        assert min(rows) > left, f"a row of the tab document was not drawn: {measured}"
        assert rows[0] == rows[1], f"a<Tab>b and eight spaces + b end apart: {measured}"
        assert rows[2] == rows[3], f"<Tab>c and ab<Tab>c end apart: {measured}"
        close(window)
        measured["exitCode"] = process.wait(timeout=5)
        assert measured["exitCode"] == 0, measured["exitCode"]
    finally:
        stop(process)
    return measured


def capture_opened(executable: Path, environment: dict, frames: Path, opened: Path) -> dict:
    """--open without --keys: open the file from the command line and save opened.png."""
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        raise_window(window)
        time.sleep(0.6)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        try:
            write_png(frames / "opened.png", width, height, capture(window, width, height))
            record = {"opened": str(opened), "capture": "opened.png", "covered": False,
                      "dpi": user.GetDpiForWindow(window), "size": {"w": width, "h": height}}
        except WindowCovered as cover:
            record = {"opened": str(opened), "covered": True, "coveredBy": cover.report()}
        close(window)
        process.wait(timeout=5)
    finally:
        stop(process)
    return record


def measure_document(window, appearance: str, rows: int, output: Path, name: str) -> dict:
    """Rows drawn, the window title, and the two status items of an opened file."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    body = body_points(width, height, dpi)
    grounds = [list(PALETTE[appearance]), list(CURRENT_LINE[appearance]), list(ACCENT)]
    band = [list(STATUS_BAND[appearance])]
    pixels = capture(window, width, height)
    write_bitmap(output / f"file-slice-{name}.bmp", pixels, width, height)
    return {
        "title": window_title(window),
        "rowInk": [ink(pixels, width, content_box(body, index, dpi), grounds)
                   for index in range(rows + 1)],
        "gutterInk": [ink(pixels, width, gutter_box(body, index, dpi),
                         gutter_grounds(pixels, width, body, grounds))
                      for index in range(rows + 1)],
        "encodingInk": ink(pixels, width, status_item_box(width, height, dpi, 1), band),
        "endingInk": ink(pixels, width, status_item_box(width, height, dpi, 2), band),
        "capture": f"file-slice-{name}.bmp",
    }


def try_saving(window, path: Path) -> dict:
    """Ctrl+S with SendInput; a session that refuses the foreground is recorded, not failed."""
    before = path.read_bytes()
    if not press_chord(window, VK_CONTROL, VK_S):
        return {"driven": False,
                "note": "the window could not take the foreground; Ctrl+S stays in the unit tests"}
    time.sleep(1.5)
    after = path.read_bytes()
    saved = {"driven": True, "bytesChanged": after != before, "title": window_title(window),
             "bytesBefore": len(before), "bytesAfter": len(after)}
    assert saved["bytesChanged"], "Ctrl+S did not change the file on disk"
    assert not saved["title"].startswith("● "), f"the unsaved mark survived the save: {saved}"
    return saved


def verify_document(executable: Path, environment: dict, appearance: str, output: Path,
                    plan: dict) -> dict:
    """Open one file with the startup argument and read the result back from the screen."""
    path = plan["path"]
    process, window, _ = start(executable, environment, [str(path)])
    try:
        assert user.SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE_NOSIZE_SHOW)
        time.sleep(0.6)
        measured = measure_document(window, appearance, plan["rows"], output, path.stem)
        measured["file"] = path.name
        assert measured["title"] == f"{path.name} - NeNe Nib", measured["title"]
        for index in range(plan["rows"]):
            assert measured["rowInk"][index] > 0, f"row {index + 1} was not drawn: {measured}"
            assert measured["gutterInk"][index] > 0, f"line number {index + 1} is missing"
        assert measured["gutterInk"][plan["rows"]] == 0, "one line too many was drawn"
        assert measured["encodingInk"] > 0, "the encoding item is empty"
        assert measured["endingInk"] > 0, "the line ending item is empty"
        write_text(window, "X")
        time.sleep(0.6)
        measured["titleAfterTyping"] = window_title(window)
        assert measured["titleAfterTyping"] == f"● {path.name} - NeNe Nib", measured
        if plan["save"]:
            measured["save"] = try_saving(window, path)
        close(window)
        measured["confirmationDismissed"] = dismiss_dialog(process, IDNO)
        measured["exitCode"] = process.wait(timeout=5)
        assert measured["exitCode"] == 0, measured["exitCode"]
    finally:
        stop(process)
    return measured


def verify_missing_document(executable: Path, environment: dict, output: Path) -> dict:
    """A startup argument that is not there is reported in one line, and the editor carries on."""
    missing = output / "documents" / "not-there.txt"
    missing.unlink(missing_ok=True)
    process, window, _ = start(executable, environment, [str(missing)])
    reported = False
    try:
        reported = acknowledge_dialog(process)
        assert reported, "a missing startup argument was opened in silence"
        time.sleep(0.5)
        result = {"reported": reported, "title": window_title(window)}
        assert result["title"] == "無題 - NeNe Nib", result["title"]
        close(window)
        # 本文は空のままなので、閉じるときに未保存の確認は出ない。
        result["confirmationAsked"] = bool(await_dialog(process, 1.5))
        assert not result["confirmationAsked"], "an untouched buffer asked about saving"
        result["exitCode"] = process.wait(timeout=5)
        assert result["exitCode"] == 0, result["exitCode"]
    finally:
        stop(process)
    return result


def screen_pixel(window, x: int, y: int) -> list[int]:
    """One composed pixel at a client point, read without capturing the whole client area."""
    point = w.POINT(x, y)
    assert user.ClientToScreen(window, c.byref(point))
    screen = user.GetDC(None)
    try:
        value = int(gdi.GetPixel(screen, point.x, point.y))
    finally:
        user.ReleaseDC(None, screen)
    assert value != CLR_INVALID, "the screen device context has no pixel at that point"
    return [value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFF]


def sample_first_paint(window, centre: tuple, background: list) -> list:
    """The centre pixel every 10 ms from the moment the window is visible until the body shows."""
    started = time.monotonic()
    samples = []
    for _ in range(FIRST_PAINT_SAMPLES):
        samples.append({"atMs": round((time.monotonic() - started) * 1000.0, 1),
                        "pixel": screen_pixel(window, centre[0], centre[1]),
                        "ours": covered_by(window) is None})
        if samples[-1]["pixel"] == background and samples[-1]["ours"]:
            break
        time.sleep(FIRST_PAINT_INTERVAL)
    return samples


def judge_first_paint(samples: list, background: list) -> dict:
    """Everything seen before the body background arrived, judged by ADR 0013's condition."""
    arrived = [index for index, entry in enumerate(samples)
               if entry["pixel"] == background and entry["ours"]]
    # `ours` が偽の列だけが返ったときは、別の窓が中央を覆っている（その面を測っても意味が無い）。
    assert arrived, (f"the body background {background} never reached the body ground point of the window;"
                     f" is another window covering it? last samples: {samples[-3:]}")
    before = [entry for entry in samples[:arrived[0]] if entry["ours"]]
    distances = [max(abs(value - ground) for value, ground in zip(entry["pixel"], background))
                 for entry in before]
    return {"samples": samples, "backgroundAtSample": arrived[0],
            "beforeFirstFrame": before,
            "blackSeen": [entry for entry in before if entry["pixel"] == BLACK],
            "whiteSeen": [entry for entry in before if entry["pixel"] == WHITE],
            "maxChannelDistance": max(distances, default=0),
            "withinOneStep": all(distance <= FIRST_PAINT_STEP for distance in distances)}


# ADR 0132: 最初の frame を WARP で描く子窓の class（src/ui/win32/CoverWindow.cpp と同じ名前）。
COVER_CLASS = "NeNeNib.Cover"


def cover_present(window) -> bool:
    """Whether the WARP cover child still sits over the client (ADR 0132 decision 2)."""
    return bool(user.FindWindowExW(window, None, COVER_CLASS, None))


def await_cover_gone(window, seconds: float = 5.0) -> bool:
    """Wait until the device is adopted and the cover child is destroyed (ADR 0132 decision 3)."""
    deadline = time.monotonic() + seconds
    while cover_present(window):
        if time.monotonic() > deadline:
            return False
        time.sleep(0.05)
    return True


def sample_adoption(window, centre: tuple, background: list) -> list:
    """The centre pixel every 10 ms from the first frame until the cover child is gone (ADR 0132).

    The same reading as sample_first_paint, kept for a few samples past the adoption so the moment
    the cover is destroyed is inside the samples.
    """
    started = time.monotonic()
    samples = []
    after = 0
    while after < ADOPTION_TAIL_SAMPLES and time.monotonic() - started < ADOPTION_SECONDS:
        samples.append({"atMs": round((time.monotonic() - started) * 1000.0, 1),
                        "pixel": screen_pixel(window, centre[0], centre[1]),
                        "ours": covered_by(window) is None,
                        "cover": cover_present(window)})
        if not samples[-1]["cover"]:
            after += 1
        time.sleep(FIRST_PAINT_INTERVAL)
    return samples


def empty_surfaces(samples: list, background: list) -> list:
    """Samples after the first frame that are not the body background (ADR 0132).

    The point is a flat stretch of body background, so once the first frame is up every sample
    must stay within ADOPTION_STEP of it on each channel. Whatever shows through for one frame at
    the swap (Mica's 32,32,32 before #1488, now what lies behind the window) is an empty surface, as
    are black and white.
    """
    def empty(value: list) -> bool:
        distance = max(abs(channel - ground) for channel, ground in zip(value, background))
        return value in (BLACK, WHITE) or distance > ADOPTION_STEP
    return [entry for entry in samples if entry["ours"] and empty(entry["pixel"])]


def verify_first_paint(executable: Path, environment: dict, appearance: str, output: Path) -> dict:
    """ADR 0013: between window_shown and the first frame the client carries nothing of ours."""
    marks = output / "first-paint-marks.json"
    marks.unlink(missing_ok=True)
    background = list(PALETTE[appearance])
    process, window, _ = start(executable, environment, ["--measure", str(marks)])
    try:
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        centre = body_ground_point(width, height, user.GetDpiForWindow(window))
        result = judge_first_paint(sample_first_paint(window, centre, background), background)
        pixels = capture(window, width, height)
        write_bitmap(output / "first-paint.bmp", pixels, width, height)
        result["centrePixelAfterFirstFrame"] = pixel(pixels, width, centre[0], centre[1])
        # 差し替えの瞬間に空の面が出ないこと（ADR 0132 の決定 3・8）。最初の frame の後から
        # 子窓が消えた後まで、同じ中央の画素を 10 ms ごとに読む。
        adoption = sample_adoption(window, centre, background)
        result["adoptionSamples"] = adoption
        result["emptyAtAdoption"] = empty_surfaces(adoption, background)
        # 差し替えた後は子窓が無く、本窓だけが描く（ADR 0132 の決定 3）。
        result["coverGoneAfterAdoption"] = await_cover_gone(window)
        close(window)
        # 本文は打っていないので未保存の確認は出ない。
        result["exitCode"] = process.wait(timeout=5)
        assert result["exitCode"] == 0, result["exitCode"]
    finally:
        stop(process)
    measured = json.loads(marks.read_text(encoding="utf-8"))
    # 最初の読みだけを見る（frame_presented は描くたびに打たれる。eng/measure-speed.py と同じ立場）。
    readings: dict = {}
    for entry in measured["marks"]:
        readings.setdefault(entry["milestone"], int(entry["qpcMicroseconds"]))
    result["processCreationToWindowShownMs"] = round(
        float(measured["processCreationToOriginMs"]) + readings["window_shown"] / 1000.0, 3)
    result["windowShownToFirstFrameMs"] = round(
        (readings["frame_presented"] - readings["window_shown"]) / 1000.0, 3)
    result["expectedBackground"] = background
    result["capture"] = "first-paint.bmp"
    # ADR 0132: 最初の device（WARP）→ 最初の frame（子窓）→ 本窓へ差し替え の順。
    adopted = readings.get("device_adopted")
    result["deviceAdopted"] = adopted is not None
    assert result["deviceAdopted"], f"the first frame was not drawn by WARP and adopted: {readings}"
    assert readings["device_created"] < readings["frame_presented"] < adopted, readings
    assert result["coverGoneAfterAdoption"], "the WARP cover child outlived the adoption"
    assert not result["emptyAtAdoption"],         f"an empty surface at the swap: {result['emptyAtAdoption']}"
    # ADR 0013 の却下の条件。ここが落ちたら、直す先はコードではなく ADR そのもの。
    assert not result["blackSeen"], f"black before the first frame: {result['blackSeen']}"
    assert not result["whiteSeen"], f"white before the first frame: {result['whiteSeen']}"
    return result


def ime_window(window) -> int:
    """The default IME window of the editor; its WM_IME_CONTROL answers for that input context."""
    return int(imm.ImmGetDefaultIMEWnd(window) or 0)


def ime_open(ime: int) -> int:
    return int(user.SendMessageW(ime, WM_IME_CONTROL, IMC_GETOPENSTATUS, 0))


def set_ime_open(ime: int, on: bool) -> None:
    user.SendMessageW(ime, WM_IME_CONTROL, IMC_SETOPENSTATUS, 1 if on else 0)


def colour_count(pixels: bytes, width: int, box: tuple, colour: tuple) -> int:
    """How many pixels inside a box are exactly one palette token (the underlines are opaque)."""
    return sum(1 for value in box_pixels(pixels, width, box) if value == list(colour))


def drive_ime_modes(window, ime: int, width: int, height: int, dpi: int) -> dict:
    """ADR 0014 decision 5: NORMAL turns the IME off, INSERT and the ordinary mode bring it back.

    The open status of the editor's own input context is readable from outside, so this needs no
    keyboard at all: the toggle and `i` and Esc all arrive as posted messages.
    """
    toggle = toggle_points(width, height, dpi)
    set_ime_open(ime, True)
    result = {"openAfterTurningItOn": ime_open(ime)}
    write_text(window, "a")
    time.sleep(0.5)
    result["openInOrdinaryMode"] = ime_open(ime)
    click(window, toggle["vim"][0], toggle["vim"][1])
    time.sleep(0.5)
    result["openInVimNormal"] = ime_open(ime)
    write_text(window, "i")
    time.sleep(0.5)
    result["openInVimInsert"] = ime_open(ime)
    press(window, VK_ESCAPE)
    time.sleep(0.5)
    result["openBackInVimNormal"] = ime_open(ime)
    click(window, toggle["ordinary"][0], toggle["ordinary"][1])
    time.sleep(0.5)
    result["openBackInOrdinaryMode"] = ime_open(ime)
    press(window, VK_BACK)
    time.sleep(0.3)
    return result


def drive_composition(window, ime: int, ground: dict, output: Path) -> dict:
    """Try a real composition: にほんご, Space to convert, Enter to commit (ADR 0014).

    Posted messages cannot reach the IME, so this is the one place that generates real keystrokes
    after taking the foreground. When the session refuses the foreground, or when the IME does not
    compose (another input mode, another IME), the run records that instead of failing; the manual
    check is written down in docs/quality/gate-proofs.md 5-h.
    """
    width, height, dpi, body = ground["size"]
    grounds = [ground["background"], ground["current"], list(ACCENT)]
    box = content_box(body, 0, dpi)
    set_ime_open(ime, True)
    if not send_keys(window, VK_NIHONGO):
        return {"foreground": False, "reason": "the session refused the foreground"}
    time.sleep(IME_SETTLE_SECONDS)
    composing = capture(window, width, height, box)
    write_bitmap(output / "ime-slice.bmp", composing, width, height)
    result = {
        "foreground": True,
        "inkWhileComposing": ink(composing, width, box, grounds),
        "imeUnderlinePixels": colour_count(composing, width, box, ground["ime"]),
        "accentPixelsWhileComposing": accent_count(composing, width, box),
        "capture": "ime-slice.bmp",
    }
    send_keys(window, [VK_SPACE])
    time.sleep(IME_SETTLE_SECONDS)
    converted = capture(window, width, height, box)
    write_bitmap(output / "ime-slice-converted.bmp", converted, width, height)
    result["inkAfterSpace"] = ink(converted, width, box, grounds)
    result["accentPixelsAfterSpace"] = accent_count(converted, width, box)
    result["captureAfterSpace"] = "ime-slice-converted.bmp"
    send_keys(window, [VK_RETURN])
    time.sleep(IME_SETTLE_SECONDS)
    committed = capture(window, width, height, box)
    write_bitmap(output / "ime-slice-committed.bmp", committed, width, height)
    result["inkAfterEnter"] = ink(committed, width, box, grounds)
    result["imeUnderlinePixelsAfterEnter"] = colour_count(committed, width, box, ground["ime"])
    result["captureAfterEnter"] = "ime-slice-committed.bmp"
    return result


def judge_composition(composed: dict) -> None:
    """Assert only what the IME actually produced; a session that never composed is recorded."""
    if not composed.get("foreground") or composed["inkWhileComposing"] == 0:
        composed["checked"] = "the IME did not compose in this session; see gate-proofs 5-h"
        return
    # 変換中は本文の行に ime の下線が出る（採用案 D15・決定 7）。
    assert composed["imeUnderlinePixels"] > 0, \
        f"no ime-coloured underline under the composed text: {composed}"
    # Space に対する IME の答えは一定しない: 変換に入って注目文節が accent になることも、
    # すでに出ている予測候補をそのまま確定することもある。前者だったときだけ注目文節を測る。
    converted = composed["accentPixelsAfterSpace"] > composed["accentPixelsWhileComposing"]
    composed["spaceOpenedATargetClause"] = converted
    # 確定すると本文に字が入り、下線は消える（本文は TextBuffer の側にある・決定 2）。
    assert composed["inkAfterEnter"] > 0, f"the committed text is not in the body: {composed}"
    assert composed["imeUnderlinePixelsAfterEnter"] == 0, \
        f"the underline survived the commit: {composed}"
    composed["checked"] = ("composed, converted and committed with real keystrokes" if converted
                           else "composed and committed with real keystrokes; Space took the "
                                "predicted candidate instead of opening a target clause")


def verify_ime(executable: Path, environment: dict, appearance: str, output: Path,
               points: float = BODY_DEFAULT_POINTS) -> dict:
    """Issue #28 / ADR 0014. A fresh editor, because this one drives the real keyboard."""
    thread_layout = user.GetKeyboardLayout(0)
    process, window, _ = start(executable, environment)
    try:
        assert user.SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE_NOSIZE_SHOW)
        time.sleep(0.4)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        dpi = user.GetDpiForWindow(window)
        thread = user.GetWindowThreadProcessId(window, None)
        language = user.GetKeyboardLayout(thread) & 0xFFFF
        ime = ime_window(window)
        result = {"keyboardLanguage": hex(language), "defaultImeWindow": bool(ime),
                  "verifierKeyboardLanguage": hex(thread_layout & 0xFFFF)}
        if not ime or language != JAPANESE_LANGUAGE:
            result["checked"] = "no Japanese IME on this machine; see gate-proofs 5-h"
            close(window)
            result["exitCode"] = process.wait(timeout=5)
            return result
        was_open = ime_open(ime)
        result["openStatusAsFound"] = was_open
        ground = {
            "size": (width, height, dpi, body_points(width, height, dpi, points)),
            "background": list(PALETTE[appearance]),
            "current": list(CURRENT_LINE[appearance]),
            "ime": IME_TOKEN[appearance],
        }
        try:
            result["modes"] = drive_ime_modes(window, ime, width, height, dpi)
            result["composition"] = drive_composition(window, ime, ground, output)
        finally:
            # この機械の IME は見つけたとおりに返す（ADR 0014 の実機の節の約束）。
            set_ime_open(ime, bool(was_open))
            result["openStatusRestored"] = ime_open(ime)
        modes = result["modes"]
        assert modes["openAfterTurningItOn"] == 1, "the IME could not be turned on from outside"
        assert modes["openInOrdinaryMode"] == 1, "the ordinary mode must not touch the IME"
        assert modes["openInVimNormal"] == 0, "Vim NORMAL must turn the IME off (decision 5)"
        assert modes["openInVimInsert"] == 1, "INSERT must bring the recorded status back"
        assert modes["openBackInVimNormal"] == 0, "Esc must turn the IME off again"
        assert modes["openBackInOrdinaryMode"] == 1, "leaving Vim must restore the status"
        assert result["openStatusRestored"] == was_open, "the machine kept the IME it was found in"
        judge_composition(result["composition"])
        close(window)
        # 本文を打ち替えたので未保存の確認が出る。破棄して閉じる。
        result["closeConfirmationDismissed"] = dismiss_dialog(process, IDNO)
        result["exitCode"] = process.wait(timeout=5)
        assert result["exitCode"] == 0, result["exitCode"]
    finally:
        stop(process)
    return result


def verify_documents(executable: Path, environment: dict, appearance: str, output: Path,
                     frames: Path | None = None) -> dict:
    documents = write_documents(output)
    utf8 = verify_document(executable, environment, appearance, output,
                           {"path": documents["utf8"], "rows": 3, "save": True})
    shift_jis = verify_document(executable, environment, appearance, output,
                                {"path": documents["shiftJis"], "rows": 2, "save": False})
    # 同じ幅の枠に違う語が入る。UTF-8 と Shift_JIS、CRLF と LF が同じ画なら何かが固定されている。
    assert utf8["encodingInk"] != shift_jis["encodingInk"], "the encoding item never changed"
    assert utf8["endingInk"] != shift_jis["endingInk"], "the line ending item never changed"
    missing = verify_missing_document(executable, environment, output)
    tabs = verify_tab_stops(executable, environment, appearance, output, frames)
    return {"utf8": utf8, "shiftJis": shift_jis, "missing": missing, "tabs": tabs}


def pane_bands(width: int, height: int, dpi: int, split: str = "none") -> tuple[list, tuple | None]:
    """The body band split like core::pane_layouts (src/core/PaneLayouts.cpp): the bands in
    position order (left or top first) and the divider, each (left, top, right, bottom).

    Both panes get (band - divider) // 2 and the remainder goes to the divider (1 DIP at least).
    This is the even share (core::SplitShare{}) only: the tool never drags the divider or sends
    the resize keys, so the uneven shares of ADR 0148's 2026-11-22 addendum are not mirrored here.
    """
    title = to_pixels(TITLE_BAR_DIPS, dpi)
    bottom = max(height - to_pixels(STATUS_BAR_DIPS, dpi), title)
    divider = max(to_pixels(DIVIDER_DIPS, dpi), 1)
    if split == "vertical":
        each = max(width - divider, 0) // 2
        return ([(0, title, each, bottom), (width - each, title, width, bottom)],
                (each, title, width - each, bottom))
    if split == "horizontal":
        each = max(bottom - title - divider, 0) // 2
        return ([(0, title, width, title + each), (0, bottom - each, width, bottom)],
                (0, title + each, width, bottom - each))
    return [(0, title, width, bottom)], None


def body_points(width: int, height: int, dpi: int, points: float = BODY_DEFAULT_POINTS,
                split: str = "none", pane: int = 0) -> dict:
    """One pane's body, mirroring core::body_layout_in (src/core/BodyLayout.cpp) on the band of
    pane_bands. With one pane it is core::body_layout. gutter and contentLeft are client x."""
    left, top, right, band_bottom = pane_bands(width, height, dpi, split)[0][pane]
    first = top + to_pixels(BODY_TOP_DIPS, dpi)
    line_height = max(to_pixels(int(points * 96 / 72 * 1.6 + 0.5), dpi), 1)
    gutter = min(to_pixels(int(BODY_GUTTER_DIPS * points / BODY_DEFAULT_POINTS + 0.5), dpi),
                 right - left)
    padding = to_pixels(int(BODY_LEFT_PADDING_DIPS * points / BODY_DEFAULT_POINTS + 0.5), dpi)
    return {
        "bandLeft": left,
        "bandTop": top,
        "bandRight": right,
        "firstRowTop": first,
        "lineHeight": line_height,
        "gutter": left + gutter,
        "contentLeft": min(left + gutter + padding, right),
        "bandBottom": band_bottom,
        "visibleLines": max((band_bottom - first) // line_height, 0),
    }


def row_middle(body: dict, index: int) -> int:
    return body["firstRowTop"] + body["lineHeight"] * index + body["lineHeight"] // 2


def caret_pixel(pixels: bytes, width: int, body: dict, index: int) -> list[int]:
    """The leftmost pixel of the caret bar when the caret sits in column one."""
    return pixel(pixels, width, body["contentLeft"], row_middle(body, index))


def row_ground(pixels: bytes, width: int, body: dict, index: int) -> list[int]:
    """A pixel far to the right of any glyph, so it shows the ground of the row."""
    return pixel(pixels, width, width - 4, row_middle(body, index))


def ink(pixels: bytes, width: int, box: tuple, grounds: list) -> int:
    """How many pixels inside a box are neither ground nor caret; that is drawn ink."""
    left, top, right, bottom = box
    return sum(1 for y in range(top, bottom) for x in range(left, right)
               if pixel(pixels, width, x, y) not in grounds)


def gutter_box(body: dict, index: int, dpi: int) -> tuple:
    top = body["firstRowTop"] + body["lineHeight"] * index
    return (0, top, body["gutter"] - to_pixels(8, dpi), top + body["lineHeight"])


def gutter_grounds(pixels: bytes, width: int, body: dict, grounds: list) -> list:
    """The grounds plus the gutter's own face (#419 paints it apart from the body), sampled at its left edge."""
    return grounds + [pixel(pixels, width, 1, row_middle(body, 1))]


def content_box(body: dict, index: int, dpi: int) -> tuple:
    top = body["firstRowTop"] + body["lineHeight"] * index
    left = body["gutter"] + to_pixels(4, dpi)
    return (left, top, left + to_pixels(60, dpi), top + body["lineHeight"])


def content_row_box(body: dict, index: int, width: int, dpi: int) -> tuple:
    """Row `index` over the whole body: from the gutter's right edge to the window's right edge.

    content_box is a narrow probe next to the gutter; a match painted by incsearch can sit
    anywhere along the row, so comparisons of painted matches use the full width. Points are
    physical pixels from body["gutter"] (already DIP -> pixels in integers) and the capture
    width, so nothing here depends on the font size or settings (Issue #539).
    """
    top = body["firstRowTop"] + body["lineHeight"] * index
    left = body["gutter"] + to_pixels(4, dpi)
    return (left, top, width, top + body["lineHeight"])


def mode_label_box(width: int, height: int, dpi: int) -> tuple:
    """The box that holds 通常 / NORMAL / INSERT, mirroring core::status_bar_layout."""
    band_top = max(height - to_pixels(STATUS_BAR_DIPS, dpi), 0)
    left = to_pixels(STATUS_PADDING_DIPS + TOGGLE_WIDTH_DIPS + STATUS_ITEM_GAP_DIPS, dpi)
    return (left, band_top, left + to_pixels(MODE_LABEL_WIDTH_DIPS, dpi), height)


def status_left_box(width: int, height: int, dpi: int) -> tuple:
    """From the mode label to the first status item, where recording @a is written (Issue #180)."""
    left = mode_label_box(width, height, dpi)[0]
    first = status_item_box(width, height, dpi, 0)
    return (left, first[1], first[0], height)


def box_pixels(pixels: bytes, width: int, box: tuple) -> list:
    """Every pixel inside a box, so two captures of the same box can be compared exactly."""
    left, top, right, bottom = box
    return [pixel(pixels, width, x, y) for y in range(top, bottom) for x in range(left, right)]


def accent_count(pixels: bytes, width: int, box: tuple) -> int:
    """How many pixels in a box are the accent; a block caret fills far more of a cell than a bar.

    A single pixel cannot tell the two shapes apart once a glyph sits under the caret, because the
    glyph is painted on top of the block in the background colour (Issue #22).
    """
    return sum(1 for value in box_pixels(pixels, width, box) if value == list(ACCENT))


def first_cell_box(body: dict, index: int, dpi: int) -> tuple:
    """The cell the caret covers in column one of a row."""
    top = body["firstRowTop"] + body["lineHeight"] * index
    return (body["contentLeft"], top, body["contentLeft"] + to_pixels(10, dpi), top + body["lineHeight"])


def status_item_boxes(width: int, height: int, dpi: int, folded: bool) -> list:
    """The four right items from the right edge, mirroring core::item_rects (folded: no language)."""
    band_top = max(height - to_pixels(STATUS_BAR_DIPS, dpi), 0)
    right = width - to_pixels(STATUS_PADDING_DIPS, dpi)
    language = len(STATUS_ITEM_WIDTH_DIPS) - 1
    boxes = [None] * len(STATUS_ITEM_WIDTH_DIPS)
    for step in reversed(range(len(STATUS_ITEM_WIDTH_DIPS))):
        if folded and step == language:
            boxes[step] = (right, band_top, right, height)
            continue
        item = to_pixels(STATUS_ITEM_WIDTH_DIPS[step], dpi)
        boxes[step] = (right - item, band_top, right, height)
        right -= item + to_pixels(STATUS_ITEM_GAP_DIPS, dpi)
    return boxes


def status_item_box(width: int, height: int, dpi: int, index: int) -> tuple:
    """A right status item (0 = 行 X, 桁 Y, 1 = 文字コード, 2 = 改行, 3 = 言語).

    Mirrors core::status_bar_layout: the language item folds to zero width when the command input
    would end left of COMMAND_INPUT_MINIMUM_DIPS (fitted_item_rects・ADR 0154 の決定 6・#893).
    """
    boxes = status_item_boxes(width, height, dpi, False)
    fits = (boxes[0][0] - to_pixels(STATUS_ITEM_GAP_DIPS, dpi)
            >= to_pixels(COMMAND_INPUT_MINIMUM_DIPS, dpi))
    return (boxes if fits else status_item_boxes(width, height, dpi, True))[index]


def write_box_png(path: Path, pixels: bytes, width: int, box: tuple) -> None:
    """Save one box of a top-down BGRA capture as a PNG, so a failed status check can be seen."""
    left, top, right, bottom = box
    rows = [pixels[(y * width + left) * 4:(y * width + right) * 4] for y in range(top, bottom)]
    write_png(path, right - left, bottom - top, b"".join(rows))


def body_ground_point(width: int, height: int, dpi: int) -> tuple:
    """The one point where only the body background shows (shared by the look and first-paint sections).

    本文の背景色の標本点。中央は空の文書の案内（operation_guide_layout の body_guide・
    幅 228 DIP を本文帯の中央に置き、左右 16 DIP 以上の余白を残す）が描かれる（#304・D42）ので使わない。
    案内の右端は中央 + 114 DIP なので、右端から 8 DIP 内側（幅 640 DIP の窓で 632 DIP）は案内の外。
    縦は title_bar の下と status の上の中ほど。DIP → 物理画素は整数演算（to_pixels）。
    設定 guide で案内を消す道は使わない（検査が設定に依存しない）。
    """
    title_bar = to_pixels(TITLE_BAR_DIPS, dpi)
    return (width - to_pixels(8, dpi), title_bar + (height - title_bar) // 2)


def verify(window, appearance: str, output: Path) -> dict:
    assert user.SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE_NOSIZE_SHOW)
    time.sleep(0.4)
    window_bounds = rectangle(window, user.GetWindowRect)
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    style = user.GetWindowLongPtrW(window, GWL_STYLE)
    title_bar = to_pixels(TITLE_BAR_DIPS, dpi)
    button = to_pixels(CAPTION_BUTTON_DIPS, dpi)
    toggle = toggle_points(width, height, dpi)
    tab = active_tab_point(dpi)
    pixels = capture(window, width, height)
    write_bitmap(output / "look-slice.bmp", pixels, width, height)
    expected = list(PALETTE[appearance])
    ground_x, ground_y = body_ground_point(width, height, dpi)
    centre = pixel(pixels, width, ground_x, ground_y)
    # 帯の地は「タブでも ＋ でも窓の操作でもない場所」。下の hitTest の HTCAPTION がそれを示す。
    title_pixel = pixel(pixels, width, width // 2, title_bar // 2)
    tab_pixel = pixel(pixels, width, tab[0], tab[1])
    resting_vim = pixel(pixels, width, toggle["vimGround"][0], toggle["vimGround"][1])
    resting_ordinary = pixel(pixels, width, toggle["ordinaryGround"][0], toggle["ordinaryGround"][1])
    expected_band = list(TITLE_BAR[appearance])
    expected_tab = list(TAB_ACTIVE[appearance])
    hits = {"close": ask_hit(window, width - button // 2, title_bar // 2),
            "caption": ask_hit(window, width // 2, title_bar // 2)}
    assert centre == expected, f"body ground pixel {centre} is not the {appearance} background {expected}"
    assert not (style & WS_POPUP), "the window must not be a WS_POPUP any more"
    assert style & WS_THICKFRAME, "WS_THICKFRAME must stay for Snap and the resize border"
    assert hits["close"] == HTCLOSE, f"the close button answered {hits['close']}"
    assert hits["caption"] == HTCAPTION, f"the empty title bar answered {hits['caption']}"
    assert resting_ordinary == list(ACCENT), f"the 通常 half starts on the accent: {resting_ordinary}"
    assert resting_vim == list(TOGGLE[appearance]), f"the resting Vim half is {resting_vim}"
    # D16: 帯は不透明の title_bar（Mica は #1488 で外した）、アクティブなタブは本文の地。
    assert title_pixel == expected_band, (f"the title bar band {title_pixel} is not the"
                                          f" {appearance} title_bar {expected_band}")
    assert tab_pixel == expected_tab, (f"the active tab {tab_pixel} is not the {appearance}"
                                       f" tab_active {expected_tab}")
    assert expected_tab == expected, "the active tab must carry the body ground (D16)"
    click(window, toggle["vim"][0], toggle["vim"][1])
    time.sleep(0.5)
    switched = capture(window, width, height)
    write_bitmap(output / "look-slice-vim.bmp", switched, width, height)
    vim_pixel = pixel(switched, width, toggle["vimGround"][0], toggle["vimGround"][1])
    ordinary_after = pixel(switched, width, toggle["ordinaryGround"][0],
                           toggle["ordinaryGround"][1])
    assert vim_pixel == list(ACCENT), f"the Vim half {vim_pixel} did not become the accent"
    assert ordinary_after == list(TOGGLE[appearance]), f"the 通常 half is still {ordinary_after}"
    # 意図は「どちらを選んだか」なので、同じ側をもう一度押しても状態は変わらない（ADR 0008 の決定 4）。
    click(window, toggle["vim"][0], toggle["vim"][1])
    time.sleep(0.5)
    repeated = capture(window, width, height)
    vim_repeat = pixel(repeated, width, toggle["vimGround"][0], toggle["vimGround"][1])
    assert vim_repeat == vim_pixel, f"selecting Vim twice changed the toggle to {vim_repeat}"
    return {
        "windowClass": WINDOW_CLASS,
        "windowRect": window_bounds,
        "clientRect": client,
        "clientSize": [width, height],
        "dpi": dpi,
        "expectedClientSize": [640 * dpi // 96, 360 * dpi // 96],
        "framelessOverlapped": bool(style & WS_THICKFRAME) and not bool(style & WS_POPUP),
        "osDrawnCaption": bool(style & WS_CAPTION),
        "visible": bool(style & WS_VISIBLE),
        "appearance": appearance,
        "expectedBackground": expected,
        "centrePixel": centre,
        "titleBarPixel": title_pixel,
        "expectedTitleBar": expected_band,
        "titleBarDiffersFromBody": title_pixel != centre,
        "tabPoint": tab,
        "activeTabPixel": tab_pixel,
        "expectedActiveTab": expected_tab,
        "windowsBuild": sys.getwindowsversion().build,
        "hitTest": hits,
        "togglePoints": toggle,
        "toggleOrdinaryPixelBefore": resting_ordinary,
        "toggleVimPixelBefore": resting_vim,
        "toggleVimPixelAfterClick": vim_pixel,
        "toggleOrdinaryPixelAfterClick": ordinary_after,
        "toggleVimPixelAfterSecondClick": vim_repeat,
        "expectedAccent": list(ACCENT),
        "capture": "look-slice.bmp",
        "captureAfterToggle": "look-slice-vim.bmp",
    }


def verify_typing(window, ground: dict, output: Path) -> dict:
    """WM_CHAR then Enter: the caret and the current line move to the second row."""
    width, height, dpi, body = ground["size"]
    grounds = [ground["background"], ground["current"], list(ACCENT)]
    before = capture(window, width, height)
    position_box = status_item_box(width, height, dpi, 0)
    status_before = ink(before, width, position_box, [ground["status"]])
    resting_caret = caret_pixel(before, width, body, 0)
    write_text(window, "abc")
    press(window, VK_RETURN)
    time.sleep(0.5)
    after = capture(window, width, height)
    write_bitmap(output / "editing-slice.bmp", after, width, height)
    typed = {
        "restingCaretPixel": resting_caret,
        "caretPixelRowTwo": caret_pixel(after, width, body, 1),
        "rowOneGround": row_ground(after, width, body, 0),
        "rowTwoGround": row_ground(after, width, body, 1),
        "rowOneInk": ink(after, width, content_box(body, 0, dpi), grounds),
        "gutterInkRowTwo": ink(after, width, gutter_box(body, 1, dpi),
                               gutter_grounds(before, width, body, grounds)),
        "statusInkBefore": status_before,
        "statusInkAfter": ink(after, width, position_box, [ground["status"]]),
        "statusBox": list(position_box),
        "capture": "editing-slice.bmp",
    }
    if typed["statusInkAfter"] == status_before:
        write_box_png(output / "typing-status-before.png", before, width, position_box)
        write_box_png(output / "typing-status-after.png", after, width, position_box)
    assert resting_caret == list(ACCENT), f"the resting caret is not the accent: {resting_caret}"
    assert typed["caretPixelRowTwo"] == list(ACCENT), "Enter did not put the caret on row two"
    assert typed["rowTwoGround"] == ground["current"], "the current line did not move to row two"
    assert typed["rowOneGround"] == ground["background"], "row one is still the current line"
    assert typed["rowOneInk"] > 0, "the typed characters were not drawn on row one"
    assert typed["gutterInkRowTwo"] > 0, "the line number 2 was not drawn"
    assert typed["statusInkAfter"] != status_before, "行 X, 桁 Y did not change"
    return typed


def verify_block_caret(window, ground: dict) -> dict:
    """The Vim toggle turns the bar caret into a block one character wide (採用案 第 1 節).

    The text is "abc" and a line break, with the bar on the empty row two. A text that ends with a
    line break has one line fewer in Vim (#1741・ADR 0188): row two is not a Vim line, so the block
    lands on "a" in row one and row two is plain background. Going back to the ordinary mode keeps
    the caret where Vim left it (a bar on row one); Down puts it back on row two for the sections
    after this one. The shapes are counted as accent pixels in the first cell, because the glyph
    under the block is painted over it (Issue #22).
    """
    width, height, dpi, body = ground["size"]
    toggle = toggle_points(width, height, dpi)
    bar_frame = capture(window, width, height)
    click(window, toggle["vim"][0], toggle["vim"][1])
    vim_frame, _ = await_accent(window, (width, height), first_cell_box(body, 0, dpi), True)
    click(window, toggle["ordinary"][0], toggle["ordinary"][1])
    time.sleep(0.5)
    restored_frame = capture(window, width, height)
    press(window, VK_DOWN)
    time.sleep(0.5)
    moved_frame = capture(window, width, height)
    cells = [first_cell_box(body, row, dpi) for row in (0, 1)]
    shapes = {
        "barCellAccent": [accent_count(bar_frame, width, cell) for cell in cells],
        "blockCellAccent": [accent_count(vim_frame, width, cell) for cell in cells],
        "vimRowTwoGround": row_ground(vim_frame, width, body, 1),
        "vimRowTwoGutterInk": ink(vim_frame, width, gutter_box(body, 1, dpi),
                                  gutter_grounds(bar_frame, width, body,
                                                 [ground["background"], ground["current"],
                                                  list(ACCENT)])),
        "restoredCellAccent": [accent_count(restored_frame, width, cell) for cell in cells],
        "caretPixelRowTwoAfterDown": caret_pixel(moved_frame, width, body, 1),
    }
    bar, block, restored = (shapes[name] for name in
                            ("barCellAccent", "blockCellAccent", "restoredCellAccent"))
    assert bar[1] > 0, f"the ordinary caret is not on row two: {bar}"
    assert block[0] > 3 * bar[1], f"the Vim caret on row one is not a block: {block} (bar {bar})"
    assert block[1] == 0, f"the Vim caret is still on row two: {block}"
    assert shapes["vimRowTwoGround"] == ground["background"], "row two is a Vim line (#1741)"
    assert shapes["vimRowTwoGutterInk"] == 0, "the line number 2 is drawn in Vim (#1741)"
    assert 0 < 3 * restored[0] < block[0], f"the caret did not go back to a bar on row one: {restored}"
    assert shapes["caretPixelRowTwoAfterDown"] == list(ACCENT), "Down did not reach row two"
    return shapes


def verify_escape(window, process, ground: dict) -> dict:
    """Esc drops a selection; it must not close the window any more (Issue #7)."""
    width, height, dpi, body = ground["size"]
    press(window, VK_ESCAPE)
    time.sleep(0.5)
    still_open = bool(user.IsWindow(window)) and process.poll() is None
    assert still_open, "Esc closed the window"
    after = capture(window, width, height)
    escaped = {"windowStillOpen": still_open,
               "caretPixelRowTwo": caret_pixel(after, width, body, 1)}
    assert escaped["caretPixelRowTwo"] == list(ACCENT), "Esc moved the caret"
    return escaped


def verify_click_caret(window, ground: dict) -> dict:
    """A posted click in the body puts the caret on the clicked line (no real pointer)."""
    width, height, dpi, body = ground["size"]
    left = body["gutter"]
    click(window, left, row_middle(body, 0))
    time.sleep(0.5)
    on_first = capture(window, width, height)
    # 行番号の欄のクリックは行頭に寄せる。2 行目は空なので桁 1 のキャレットがそのまま出る。
    click(window, to_pixels(6, dpi), row_middle(body, 1))
    time.sleep(0.5)
    on_second = capture(window, width, height)
    # 最後の行より下のクリックは最も近い（最後の）行へ寄せる。
    click(window, left, body["bandBottom"] - to_pixels(4, dpi))
    time.sleep(0.5)
    below = capture(window, width, height)
    placed = {
        "caretRowOneAfterClickingRowOne": caret_pixel(on_first, width, body, 0),
        "caretRowTwoAfterClickingRowOne": caret_pixel(on_first, width, body, 1),
        "caretRowTwoAfterClickingGutter": caret_pixel(on_second, width, body, 1),
        "caretRowOneAfterClickingGutter": caret_pixel(on_second, width, body, 0),
        "caretRowTwoAfterClickingBelow": caret_pixel(below, width, body, 1),
    }
    assert placed["caretRowOneAfterClickingRowOne"] == list(ACCENT), "the click missed row one"
    assert placed["caretRowTwoAfterClickingRowOne"] != list(ACCENT), "the caret stayed on row two"
    assert placed["caretRowTwoAfterClickingGutter"] == list(ACCENT), "the gutter click missed"
    assert placed["caretRowOneAfterClickingGutter"] != list(ACCENT), "the caret stayed on row one"
    assert placed["caretRowTwoAfterClickingBelow"] == list(ACCENT), "a click below the last line"
    return placed


def verify_backspace(window, ground: dict) -> dict:
    """Two Backspaces put the buffer back on one line."""
    width, height, dpi, body = ground["size"]
    grounds = [ground["background"], ground["current"], list(ACCENT)]
    press(window, VK_BACK, 2)
    time.sleep(0.5)
    after = capture(window, width, height)
    erased = {
        "rowOneGround": row_ground(after, width, body, 0),
        "rowTwoGround": row_ground(after, width, body, 1),
        "gutterInkRowTwo": ink(after, width, gutter_box(body, 1, dpi),
                               gutter_grounds(after, width, body, grounds)),
        "rowOneInk": ink(after, width, content_box(body, 0, dpi), grounds),
    }
    assert erased["rowOneGround"] == ground["current"], "the caret did not return to row one"
    assert erased["rowTwoGround"] == ground["background"], "row two is still painted"
    assert erased["gutterInkRowTwo"] == 0, "the line number 2 is still drawn"
    assert erased["rowOneInk"] > 0, "Backspace removed more than the two code points"
    return erased


def await_ink(window, size: tuple, box: tuple, grounds: list, wanted: bool,
              seconds: float = 8.0) -> tuple[bytes, int]:
    """Capture until a box has ink (or has none), or until the deadline says it never will.

    Drawing is coalesced into one WM_PAINT after the posted messages drain (ADR 0011 decision 6),
    so the picture arrives when the queue is empty rather than after a fixed sleep. Waiting for the
    expected state and then asserting it is the same check with a deadline instead of a guess.
    """
    width, height = size
    deadline = time.monotonic() + seconds
    while True:
        pixels = capture(window, width, height)
        amount = ink(pixels, width, box, grounds)
        if (amount > 0) == wanted or time.monotonic() > deadline:
            return pixels, amount
        time.sleep(0.1)


def await_accent(window, size: tuple, box: tuple, wanted: bool,
                 seconds: float = 8.0) -> tuple[bytes, int]:
    """Capture until a Vim block caret appears in a cell, or the deadline expires."""
    width, height = size
    deadline = time.monotonic() + seconds
    while True:
        pixels = capture(window, width, height)
        amount = accent_count(pixels, width, box)
        if (amount > 0) == wanted or time.monotonic() > deadline:
            return pixels, amount
        time.sleep(0.1)


def verify_scrolling(window, ground: dict, output: Path) -> dict:
    """200 Enters, then PgUp back to the top and PgDn away from it again."""
    width, height, dpi, body = ground["size"]
    grounds = [ground["background"], ground["current"], list(ACCENT)]
    size, box = (width, height), content_box(body, 0, dpi)
    press(window, VK_RETURN, TYPED_LINES)
    bottom, bottom_ink = await_ink(window, size, box, grounds, False)
    write_bitmap(output / "editing-slice-scrolled.bmp", bottom, width, height)
    press(window, VK_PRIOR, PAGE_KEYS)
    _, top_ink = await_ink(window, size, box, grounds, True)
    press(window, VK_NEXT)
    _, paged_ink = await_ink(window, size, box, grounds, False)
    scrolled = {
        "typedLines": TYPED_LINES,
        "visibleLines": body["visibleLines"],
        "rowOneInkAtBottom": bottom_ink,
        "rowOneInkAtTop": top_ink,
        "rowOneInkAfterPageDown": paged_ink,
        "capture": "editing-slice-scrolled.bmp",
    }
    assert scrolled["rowOneInkAtBottom"] == 0, "the first line is still visible after 200 Enters"
    assert scrolled["rowOneInkAtTop"] > 0, "PgUp did not bring the first line back"
    assert scrolled["rowOneInkAfterPageDown"] == 0, "PgDn did not scroll away from the first line"
    return scrolled


def verify_vim(window, ground: dict, output: Path, frames: Path | None = None) -> dict:
    """Issue #22: the toggle enters NORMAL, ihello<Esc> types hello, 0x leaves ello.

    Issue #43 adds the second slice: yyp yanks the line and puts it below, so the body grows a
    second row. Issue #53 adds the third: V names VISUAL LINE on the status bar and d takes that
    row away again. The buffer is empty when this runs and four undos put it back (the insert, the
    x, the put and the Vd are one unit each), so the editing checks that follow still start from an
    empty 無題 buffer. Vim needs no modifier for any of these keys.

    Issue #148 adds incsearch: after the undos, `ialpha beta beta<Esc>0/be` paints the previewed
    match while typing (saved as <frames>/vimIncsearch.png with --capture), Esc takes it away, and
    one more undo empties the buffer again. Issue #168 adds Ctrl-G while typing: the current match
    moves to the second `be` (<frames>/vimIncsearchHop.png); Ctrl+G needs SendInput, so a session
    that refuses the foreground records the hop as unconfirmed instead of failing.

    Issue #180 adds the recording indicator: right after entering NORMAL, `qa` writes
    `recording @a` next to the mode label (<frames>/vimRecording.png with --capture) and the
    stopping `q` takes it away again. Register a stays empty, so nothing else changes.
    """
    width, height, dpi, body = ground["size"]
    grounds = [ground["background"], ground["current"], list(ACCENT)]
    toggle = toggle_points(width, height, dpi)
    label = mode_label_box(width, height, dpi)
    cell = first_cell_box(body, 0, dpi)
    size, content = (width, height), content_box(body, 0, dpi)
    whole_row = content_row_box(body, 0, width, dpi)
    click(window, toggle["vim"][0], toggle["vim"][1])
    time.sleep(0.5)
    normal = capture(window, width, height)
    # Issue #180: 録画中はモード表示の隣に recording @a が出て、止める q で消える（ADR 0046 決定 8）。
    beside = status_left_box(width, height, dpi)
    write_text(window, "qa")
    time.sleep(0.5)
    recording = capture(window, width, height)
    snapshot(frames, window, "vimRecording")
    write_text(window, "q")
    time.sleep(0.5)
    stopped = capture(window, width, height)
    write_text(window, "i")
    time.sleep(0.5)
    inserting = capture(window, width, height)
    snapshot(frames, window, "vimInsertCaret")
    write_text(window, "hello")
    typed, typed_ink = await_ink(window, size, content, grounds, True)
    write_bitmap(output / "vim-slice.bmp", typed, width, height)
    press(window, VK_ESCAPE)
    time.sleep(0.5)
    write_text(window, "0")
    time.sleep(0.5)
    back = capture(window, width, height)
    snapshot(frames, window, "vimNormalCaret")
    write_text(window, "x")
    time.sleep(0.5)
    shortened = capture(window, width, height)
    # Issue #43: yy puts the line in the unnamed register and p opens a second row below it.
    write_text(window, "yyp")
    second_row = content_box(body, 1, dpi)
    put, put_ink = await_ink(window, size, second_row, grounds, True)
    write_bitmap(output / "vim-put.bmp", put, width, height)
    # Issue #53: V は行を選んで VISUAL LINE を名乗り、d はその行をまるごと消す（本文が 1 行に戻る）。
    write_text(window, "V")
    time.sleep(0.5)
    visual = capture(window, width, height)
    write_text(window, "d")
    time.sleep(0.5)
    unput = capture(window, width, height)
    write_text(window, "uuuu")
    time.sleep(0.5)
    # Issue #148: 入力中の当たりは engine の外の preview で、Esc で消える（ADR 0041）。
    write_text(window, "ialpha beta beta")
    press(window, VK_ESCAPE)
    write_text(window, "0")
    time.sleep(0.5)
    unsearched = capture(window, width, height)
    write_text(window, "/")
    time.sleep(0.5)
    opened = capture(window, width, height)
    write_text(window, "be")
    time.sleep(0.5)
    previewing = capture(window, width, height)
    snapshot(frames, window, "vimIncsearch")
    # Issue #168: Ctrl-G は preview の当たりを次の `be` へ動かす（ADR 0043）。修飾鍵は SendInput。
    hop = {"status": "unconfirmed", "reason": "foreground acquisition failed"}
    if press_chord(window, VK_CONTROL, ord("G")):
        time.sleep(0.5)
        hopped = capture(window, width, height)
        snapshot(frames, window, "vimIncsearchHop")
        hop = {"status": "confirmed",
               "movedTheCurrentMatch":
                   box_pixels(hopped, width, whole_row) != box_pixels(previewing, width, whole_row)}
        assert hop["movedTheCurrentMatch"], "Ctrl-G did not move the incsearch preview"
    press(window, VK_ESCAPE)
    time.sleep(0.5)
    cancelled = capture(window, width, height)
    write_text(window, "u")
    time.sleep(0.5)
    # ブロックのキャレットは本文の枠に掛かるので、字形が消えたことは通常モードに戻してから測る。
    click(window, toggle["ordinary"][0], toggle["ordinary"][1])
    ordinary, cleared_ink = await_ink(window, size, content, grounds, False)
    result = {
        "inkAfterTyping": typed_ink,
        "inkAfterRemoving": ink(shortened, width, content, grounds),
        "inkAfterUndoing": cleared_ink,
        "recordingChangedTheStatusBar":
            box_pixels(recording, width, beside) != box_pixels(normal, width, beside),
        "stoppingTookTheRecordingAway":
            box_pixels(stopped, width, beside) == box_pixels(normal, width, beside),
        "insertChangedTheModeLabel":
            box_pixels(inserting, width, label) != box_pixels(normal, width, label),
        "escapeBroughtTheNormalLabelBack":
            box_pixels(back, width, label) == box_pixels(normal, width, label),
        "ordinaryLabelDiffers":
            box_pixels(ordinary, width, label) != box_pixels(normal, width, label),
        "accentInTheInsertCell": accent_count(inserting, width, cell),
        "accentInTheNormalCell": accent_count(back, width, cell),
        "inkInTheSecondRowAfterPutting": put_ink,
        "inkInTheSecondRowBeforePutting": ink(shortened, width, second_row, grounds),
        "visualLineChangedTheModeLabel":
            box_pixels(visual, width, label) != box_pixels(normal, width, label),
        "inkInTheSecondRowAfterVisualDelete": ink(unput, width, second_row, grounds),
        "incsearchPaintedTheFirstRow":
            box_pixels(previewing, width, whole_row) != box_pixels(opened, width, whole_row),
        "escapeTookThePreviewAway":
            box_pixels(cancelled, width, content) == box_pixels(unsearched, width, content),
        "incsearchHop": hop,
        "capture": "vim-slice.bmp",
        "capturePut": "vim-put.bmp",
    }
    assert result["inkAfterTyping"] > 0, "ihello did not draw anything"
    assert result["recordingChangedTheStatusBar"], "qa did not say recording @a"
    assert result["stoppingTookTheRecordingAway"], "the stopping q left recording @a behind"
    assert result["insertChangedTheModeLabel"], "the status bar did not say INSERT"
    assert result["escapeBroughtTheNormalLabelBack"], "Esc did not bring NORMAL back"
    assert result["ordinaryLabelDiffers"], "the ordinary label looks like NORMAL"
    assert result["accentInTheInsertCell"] > 0, "the INSERT caret was not drawn"
    assert result["accentInTheNormalCell"] > 2 * result["accentInTheInsertCell"], \
        (f"the NORMAL caret is not wider than the INSERT bar: normal={result['accentInTheNormalCell']}"
         f" insert={result['accentInTheInsertCell']} cell={cell}")
    assert 0 < result["inkAfterRemoving"] < result["inkAfterTyping"], "0x did not remove one glyph"
    assert result["inkInTheSecondRowBeforePutting"] == 0, "the buffer had a second row already"
    assert result["inkInTheSecondRowAfterPutting"] > 0, "yyp did not put a second line"
    assert result["visualLineChangedTheModeLabel"], "the status bar did not say VISUAL LINE"
    assert result["inkInTheSecondRowAfterVisualDelete"] == 0, "Vd did not take the line away"
    assert result["incsearchPaintedTheFirstRow"], "typing /be did not paint the previewed match"
    assert result["escapeTookThePreviewAway"], "Esc did not take the incsearch preview away"
    assert result["inkAfterUndoing"] == 0, f"five undos did not empty the line: {result}"
    return result


def verify_vim_viewport(window, ground: dict, output: Path) -> dict:
    """Issue #58: check Vim viewport motions through the real window input path."""
    width, height, dpi, body = ground["size"]
    grounds = [ground["background"], ground["current"], list(ACCENT)]
    size = (width, height)
    first_row = content_box(body, 0, dpi)
    first_row_probe = (body["gutter"] + to_pixels(16, dpi), first_row[1], first_row[2], first_row[3])
    marker = "VIEWPORT-TOP"
    blank_lines = max(body["visibleLines"] * 3, 3) + 1
    click(window, toggle_points(width, height, dpi)["vim"][0],
          toggle_points(width, height, dpi)["vim"][1])
    time.sleep(0.3)
    write_text(window, "i" + marker)
    press(window, VK_RETURN, blank_lines)
    write_text(window, "VIEWPORT-BOTTOM")
    press(window, VK_ESCAPE)

    def return_to_top() -> int:
        write_text(window, "999k0")
        _, ink_at_top = await_ink(window, size, first_row_probe, grounds, True)
        top_cell = first_cell_box(body, 0, dpi)
        shifted_cell = (top_cell[0] + to_pixels(3, dpi), top_cell[1], top_cell[2], top_cell[3])
        _, top_accent = await_accent(window, size, shifted_cell, True)
        assert top_accent > 0, "999k0 did not settle on a NORMAL block caret"
        return ink_at_top

    top_ink = return_to_top()

    def check_page_pair() -> dict:
        return_to_top()
        press(window, VK_NEXT)
        down_pixels, down = await_ink(window, size, first_row_probe, grounds, False)
        write_bitmap(output / "vim-viewport-page-down.bmp", down_pixels, width, height)
        press(window, VK_PRIOR)
        up_pixels, up = await_ink(window, size, first_row_probe, grounds, True)
        write_bitmap(output / "vim-viewport-page-up.bmp", up_pixels, width, height)
        return {"pageDownFirstRowInk": down, "pageUpFirstRowInk": up}

    def check_ctrl_pair(key_down: int, key_up: int, name: str) -> dict:
        return_to_top()
        moved = press_chord(window, VK_CONTROL, key_down)
        if not moved:
            return {"status": "unconfirmed", "reason": "foreground acquisition failed"}
        down_pixels, down = await_ink(window, size, first_row_probe, grounds, False)
        write_bitmap(output / f"vim-viewport-{name}-down.bmp", down_pixels, width, height)
        returned = press_chord(window, VK_CONTROL, key_up)
        if not returned:
            return {"status": "unconfirmed", "reason": "foreground acquisition failed after movement",
                    "movedFirstRowInk": down}
        up_pixels, up = await_ink(window, size, first_row_probe, grounds, True)
        write_bitmap(output / f"vim-viewport-{name}-up.bmp", up_pixels, width, height)
        return {"status": "confirmed", "movedFirstRowInk": down, "returnedFirstRowInk": up}

    return_to_top()
    write_text(window, "M")
    expected_middle = max(body["visibleLines"] - 1, 0) // 2
    middle_cell = first_cell_box(body, expected_middle, dpi)
    middle, m_accent = await_accent(window, size, middle_cell, True)
    write_bitmap(output / "vim-viewport-m.bmp", middle, width, height)
    write_text(window, "L")
    expected_lower = max(body["visibleLines"] - 1, 0)
    lower_cell = first_cell_box(body, expected_lower, dpi)
    lower, l_accent = await_accent(window, size, lower_cell, True)
    write_bitmap(output / "vim-viewport-l.bmp", lower, width, height)
    write_text(window, "H")
    h_cell = first_cell_box(body, 0, dpi)
    h, h_accent = await_accent(window, size, h_cell, True)
    write_bitmap(output / "vim-viewport-h.bmp", h, width, height)
    result = {
        "marker": marker,
        "visibleLines": body["visibleLines"],
        "topInk": top_ink,
        "hAccent": h_accent,
        "mAccent": m_accent,
        "lAccent": l_accent,
        "page": check_page_pair(),
        "ctrlD_U": check_ctrl_pair(ord("D"), ord("U"), "ctrl-d-u"),
        "ctrlF_B": check_ctrl_pair(ord("F"), ord("B"), "ctrl-f-b"),
    }
    (output / "vim-viewport-results.json").write_text(json.dumps(result, indent=2) + "\n",
                                                         encoding="utf-8")
    assert result["topInk"] > 0, "the viewport marker was not drawn at the top"
    assert result["hAccent"] > 0, "H did not place the caret on the first visible row"
    assert result["mAccent"] > 0, "M did not place the caret on the middle visible row"
    assert result["lAccent"] > 0, "L did not place the caret on the last visible row"
    assert result["page"]["pageDownFirstRowInk"] == 0, "PgDn left the top marker visible"
    assert result["page"]["pageUpFirstRowInk"] > 0, "PgUp did not return to the top marker"
    for name in ("ctrlD_U", "ctrlF_B"):
        if result[name]["status"] == "confirmed":
            assert result[name]["movedFirstRowInk"] == 0, f"{name} did not move from the top"
            assert result[name]["returnedFirstRowInk"] > 0, f"{name} did not return to the top"
    write_text(window, "u")
    _, empty_ink = await_ink(window, size, first_row_probe, grounds, False)
    result["emptyAfterUndoInk"] = empty_ink
    assert result["emptyAfterUndoInk"] == 0, "undo did not return the viewport body to empty"
    click(window, toggle_points(width, height, dpi)["ordinary"][0],
          toggle_points(width, height, dpi)["ordinary"][1])
    time.sleep(0.3)
    return result


def verify_editing(window, process, appearance: str, output: Path,
                   frames: Path | None = None) -> dict:
    """Drive the editing keys with posted messages and read the result back as pixels."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    # 直前の検査は Vim モードで終わる。キャレットをバーに戻してから編集を測る（採用案 第 1 節）。
    toggle = toggle_points(width, height, dpi)
    click(window, toggle["ordinary"][0], toggle["ordinary"][1])
    time.sleep(0.5)
    ground = {
        "size": (width, height, dpi, body_points(width, height, dpi)),
        "background": list(PALETTE[appearance]),
        "current": list(CURRENT_LINE[appearance]),
        "status": list(STATUS_BAND[appearance]),
    }
    result = {"body": body_points(width, height, dpi)}
    # Vim の鍵は本文が空のうちに測り、u で空へ戻してから通常モードの編集を測る（Issue #22）。
    result["vim"] = verify_vim(window, ground, output, frames)
    snapshot(frames, window, "vim")
    result["vimViewport"] = verify_vim_viewport(window, ground, output)
    snapshot(frames, window, "vimViewport")
    result["typing"] = verify_typing(window, ground, output)
    snapshot(frames, window, "typing")
    result["caretShapes"] = verify_block_caret(window, ground)
    snapshot(frames, window, "caretShapes")
    result["escape"] = verify_escape(window, process, ground)
    snapshot(frames, window, "escape")
    result["clickedCaret"] = verify_click_caret(window, ground)
    snapshot(frames, window, "clickedCaret")
    result["backspace"] = verify_backspace(window, ground)
    snapshot(frames, window, "backspace")
    result["scrolling"] = verify_scrolling(window, ground, output)
    snapshot(frames, window, "scrolling")
    # Ctrl の組み合わせは PostMessageW では作れない（GetKeyState は実キーだけを見る）。
    result["modifierKeysCovered"] = (
        "Vim viewport Ctrl-d/u/f/b uses press_chord; other modifier shortcuts are covered by "
        "unit tests (posted messages carry no modifier state)"
    )
    return result


class ForegroundRefused(RuntimeError):
    """A tab chord could not be sent, because the session refused the foreground."""


def tab_strip(width: int, dpi: int, count: int) -> dict:
    """The strip of `count` tabs, mirroring core::title_bar_layout (src/core/TitleBarLayout.cpp).

    Only the fields the tab check reads: the tabs' left edge, width and gap, whether the band
    overflows (strip_limit / overflows / tab_width_for) and the right edge of the add button.
    """
    left = to_pixels(TAB_LEFT_DIPS, dpi)
    gap = to_pixels(TAB_GAP_DIPS, dpi)
    minimum = to_pixels(TAB_MINIMUM_DIPS, dpi)
    limit = (width - to_pixels(CAPTION_BUTTON_DIPS, dpi) * 3 - to_pixels(GRAB_DIPS, dpi)
             - to_pixels(ADD_TAB_DIPS, dpi) - gap)
    overflowing = minimum * count + gap * (count - 1) > max(limit - left, 0)
    share = int((limit - left - gap * (count - 1)) / count)  # C++ の整数除算は 0 へ丸める
    tab_width = minimum if overflowing else min(max(share, minimum),
                                                to_pixels(TAB_MAXIMUM_DIPS, dpi))
    add_left = left + tab_width * count + gap * (count - 1) + gap
    return {"left": left, "tabWidth": tab_width, "gap": gap, "overflowing": overflowing,
            "addRight": add_left + to_pixels(ADD_TAB_DIPS, dpi)}


def tab_row_middle(dpi: int) -> int:
    return to_pixels(TAB_TOP_DIPS, dpi) + to_pixels(TAB_HEIGHT_DIPS, dpi) // 2


def tab_count_from_hits(window, width: int, dpi: int) -> int:
    """How many tabs the band holds: the right edge of the add button read from WM_NCHITTEST.

    Right of the add button up to the window buttons is the grab area (HTCAPTION); the add button
    and the tabs are HTCLIENT (caption_code in src/ui/win32/EditorWindow.cpp). Returns 0 when no
    count up to 20 lays the add button out there, or when the band overflows.
    """
    y = tab_row_middle(dpi)
    x = width - to_pixels(CAPTION_BUTTON_DIPS, dpi) * 3 - 1
    while x >= 0 and ask_hit(window, x, y) == HTCAPTION:
        x -= 1
    for count in range(1, 21):
        strip = tab_strip(width, dpi, count)
        if not strip["overflowing"] and strip["addRight"] == x + 1:
            return count
    return 0


def active_tabs(pixels: bytes, width: int, dpi: int, count: int, appearance: str) -> list[int]:
    """The band positions whose face is tab_active, read where active_tab_point reads the first."""
    strip = tab_strip(width, dpi, count)
    padding = to_pixels(TAB_PADDING_LEFT_DIPS, dpi)
    y = tab_row_middle(dpi)
    face = list(TAB_ACTIVE[appearance])
    return [index for index in range(count)
            if pixel(pixels, width,
                     strip["left"] + index * (strip["tabWidth"] + strip["gap"]) + padding // 2,
                     y) == face]


def read_band(window, appearance: str) -> dict:
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    count = tab_count_from_hits(window, width, dpi)
    pixels = capture(window, width, height)
    return {"count": count, "active": active_tabs(pixels, width, dpi, count, appearance),
            "title": window_title(window)}


def tab_chord(window, modifiers: list[int], key: int) -> None:
    if not press_combination(window, modifiers, key):
        raise ForegroundRefused("the window could not take the foreground")
    time.sleep(TAB_SETTLE_SECONDS)


def tab_held(window, modifiers: list[int], key: int, times: int) -> None:
    if not press_held_repeat(window, modifiers, key, times):
        raise ForegroundRefused("the window could not take the foreground")
    time.sleep(TAB_SETTLE_SECONDS)


def expect_band(window, appearance: str, count: int, active: int, step: str) -> dict:
    band = read_band(window, appearance)
    assert band["count"] == count, f"{step}: the band holds {band['count']} tabs, not {count}"
    assert band["active"] == [active], f"{step}: the active face is at {band['active']}"
    return band


def drive_tab_keys(window, process, appearance: str, frames: Path | None) -> dict:
    """Ctrl+T / Ctrl+Tab / Ctrl+Shift+Tab / Ctrl+F4 / Ctrl+W, and the keys the input line keeps."""
    steps = {"start": expect_band(window, appearance, 1, 0, "start")}
    tab_chord(window, [VK_CONTROL], VK_T)
    tab_chord(window, [VK_CONTROL], VK_T)
    steps["opened"] = expect_band(window, appearance, 3, 2, "Ctrl+T twice")
    assert steps["opened"]["title"] == "無題 - NeNe Nib", steps["opened"]["title"]
    snapshot(frames, window, "tabsOpened")
    # Ctrl+Tab walks the recently used order (ADR 0058): 3rd, 2nd, 1st after two Ctrl+T.
    tab_chord(window, [VK_CONTROL], VK_TAB)
    steps["next"] = expect_band(window, appearance, 3, 1, "Ctrl+Tab goes to the tab used before")
    tab_chord(window, [VK_CONTROL], VK_TAB)
    steps["nextAgain"] = expect_band(window, appearance, 3, 2, "Ctrl+Tab again goes back")
    tab_held(window, [VK_CONTROL], VK_TAB, 2)
    steps["heldTwice"] = expect_band(window, appearance, 3, 0,
                                     "Ctrl held over two Tabs reaches the third tab in the order")
    # The order is now 1st, 3rd, 2nd; the reverse walk from the front wraps to its end.
    tab_chord(window, [VK_CONTROL, VK_SHIFT], VK_TAB)
    steps["previous"] = expect_band(window, appearance, 3, 1,
                                    "Ctrl+Shift+Tab walks the order backwards and wraps")
    tab_chord(window, [VK_CONTROL], VK_F4)
    steps["closedByF4"] = expect_band(window, appearance, 2, 1, "Ctrl+F4")
    tab_chord(window, [VK_CONTROL], VK_W)
    steps["closedByW"] = expect_band(window, appearance, 1, 0, "Ctrl+W in the ordinary mode")
    steps["askedWhileClosing"] = bool(await_dialog(process, 0.3))
    assert not steps["askedWhileClosing"], "closing untouched tabs asked about saving"
    client = rectangle(window, user.GetClientRect)
    dpi = user.GetDpiForWindow(window)
    toggle = toggle_points(client[2] - client[0], client[3] - client[1], dpi)
    click(window, toggle["vim"][0], toggle["vim"][1])
    time.sleep(TAB_SETTLE_SECONDS)
    tab_chord(window, [VK_CONTROL], VK_W)
    steps["vimControlW"] = expect_band(window, appearance, 1, 0, "Ctrl+W in the Vim mode")
    assert user.IsWindow(window) and process.poll() is None, "Ctrl+W in Vim closed the window"
    # Vim の Ctrl+W は engine の `Ctrl-w` で 2 打鍵目を待つ（ADR 0148 の決定 7・#684）。Esc で
    # 待ちを解いてから `/` を打つ（でないと `/` は表に無い 2 打鍵目として捨てられる）。
    press(window, VK_ESCAPE)
    time.sleep(TAB_SETTLE_SECONDS)
    write_text(window, "/")
    time.sleep(TAB_SETTLE_SECONDS)
    tab_chord(window, [VK_CONTROL], VK_T)
    steps["searchControlT"] = expect_band(window, appearance, 1, 0, "Ctrl+T on the / line")
    snapshot(frames, window, "tabsSearchLine")
    press(window, VK_ESCAPE)
    time.sleep(TAB_SETTLE_SECONDS)
    return steps


def write_tab_documents(output: Path) -> list[Path]:
    folder = output / "documents"
    folder.mkdir(parents=True, exist_ok=True)
    paths = [folder / "tab-left.txt", folder / "tab-right.txt"]
    for path in paths:
        path.write_bytes(b"tab\r\n")
    return paths


def confirm_in_band_order(executable: Path, environment: dict, output: Path) -> dict:
    """Two unsaved tabs: closing the window asks left to right; No, then Cancel keeps it open."""
    left, right = write_tab_documents(output)
    process, window, _ = start(executable, environment, [str(left), str(right)])
    try:
        raise_window(window)
        time.sleep(0.6)
        write_text(window, "X")
        time.sleep(TAB_SETTLE_SECONDS)
        tab_chord(window, [VK_CONTROL], VK_TAB)
        write_text(window, "X")
        time.sleep(TAB_SETTLE_SECONDS)
        close(window)
        result = {"firstDialog": bool(await_dialog(process)), "firstTitle": window_title(window)}
        assert result["firstDialog"], "closing the window did not ask about the unsaved tabs"
        assert result["firstTitle"] == f"● {left.name} - NeNe Nib", result
        assert dismiss_dialog(process, IDNO)
        result["secondDialog"] = bool(await_dialog(process))
        result["secondTitle"] = window_title(window)
        assert result["secondDialog"], "the second unsaved tab was closed without asking"
        assert result["secondTitle"] == f"● {right.name} - NeNe Nib", result
        assert dismiss_dialog(process, IDCANCEL)
        time.sleep(TAB_SETTLE_SECONDS)
        result["stayedOpen"] = bool(user.IsWindow(window)) and process.poll() is None
        assert result["stayedOpen"], "Cancel on the second confirmation closed the window"
        result["filesUntouched"] = all(path.read_bytes() == b"tab\r\n" for path in (left, right))
        assert result["filesUntouched"], "answering No or Cancel wrote a file"
        return result
    finally:
        stop(process)


def verify_tabs(executable: Path, environment: dict, appearance: str, output: Path,
                frames: Path | None) -> dict:
    """Issue #239: the tab keys (ADR 0056 decision 10) in two launches of their own."""
    process, window, _ = start(executable, environment)
    try:
        raise_window(window)
        time.sleep(0.6)
        try:
            result = {"driven": True, "keys": drive_tab_keys(window, process, appearance, frames)}
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the tab keys stay in the unit tests"}
        close(window)
        dismiss_dialog(process, IDNO)
        process.wait(timeout=5)
    finally:
        stop(process)
    try:
        result["closeInBandOrder"] = confirm_in_band_order(executable, environment, output)
    except ForegroundRefused as refused:
        result["closeInBandOrder"] = {"driven": False, "note": str(refused)}
    return result


def write_restore_documents(output: Path) -> list[Path]:
    folder = output / "documents"
    folder.mkdir(parents=True, exist_ok=True)
    paths = [folder / f"restore-{name}.txt" for name in ("first", "second", "third")]
    for path in paths:
        path.write_bytes(f"{path.stem}\r\nl2\r\nl3\r\nl4\r\nl5\r\n".encode("ascii"))
    return paths


def click_tab(window, count: int, index: int) -> None:
    """Post a click on the title side of tab `index` of `count` (left of its close button)."""
    client = rectangle(window, user.GetClientRect)
    dpi = user.GetDpiForWindow(window)
    strip = tab_strip(client[2] - client[0], dpi, count)
    x = strip["left"] + index * (strip["tabWidth"] + strip["gap"]) + to_pixels(TAB_PADDING_LEFT_DIPS,
                                                                               dpi)
    click(window, x, tab_row_middle(dpi))
    time.sleep(TAB_SETTLE_SECONDS)


def caret_row(window, appearance: str) -> dict:
    """Which body row has the current line ground, and whether the caret bar sits in column one."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    body = body_points(width, height, dpi)
    pixels = capture(window, width, height)
    current = list(CURRENT_LINE[appearance])
    rows = [index for index in range(min(body["visibleLines"], 5))
            if row_ground(pixels, width, body, index) == current]
    return {"currentRows": rows,
            "caretInColumnOne": [index for index in range(min(body["visibleLines"], 5))
                                 if caret_pixel(pixels, width, body, index) == list(ACCENT)]}


def status_ink(window, appearance: str) -> int:
    """Ink left of the status items, where the one-line notice is written (recorded, not judged)."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    pixels = capture(window, width, height)
    grounds = [list(STATUS_BAND[appearance]), list(TOGGLE[appearance]), list(ACCENT)]
    return ink(pixels, width, status_left_box(width, height, dpi), grounds)


def closed_cleanly(window, process) -> int:
    close(window)
    code = process.wait(timeout=5)
    assert code == 0, f"closing the window exited with {code}"
    return code


def started(executable: Path, environment: dict, arguments: list[str] | None = None, *,
            keep_session: bool) -> tuple:
    process, window, _ = start(executable, environment, arguments, keep_session=keep_session)
    raise_window(window)
    time.sleep(0.6 + TAB_SETTLE_SECONDS)
    return process, window


def remember_three(executable: Path, environment: dict, appearance: str,
                   paths: list[Path]) -> dict:
    """(a) Three files from the command line, the second tab watched with the caret on line 3."""
    process, window = started(executable, environment, [str(path) for path in paths],
                              keep_session=False)
    try:
        step = {"opened": expect_band(window, appearance, 3, 2, "three files opened")}
        click_tab(window, 3, 1)
        step["switched"] = expect_band(window, appearance, 3, 1, "the second tab clicked")
        client = rectangle(window, user.GetClientRect)
        dpi = user.GetDpiForWindow(window)
        body = body_points(client[2] - client[0], client[3] - client[1], dpi)
        # 行番号の欄のクリックは行頭に寄せる（verify_click_caret と同じ）。3 行目の桁 1 に置く。
        click(window, to_pixels(6, dpi), row_middle(body, 2))
        time.sleep(TAB_SETTLE_SECONDS)
        step["caret"] = caret_row(window, appearance)
        assert step["caret"]["currentRows"] == [2], step["caret"]
        step["closeExitCode"] = closed_cleanly(window, process)
    finally:
        stop(process)
    listed = Path(environment["LOCALAPPDATA"]) / "NeNeNib" / "session.v2"
    step["listWritten"] = listed.is_file()
    assert step["listWritten"], "closing the window wrote no session.v2"
    return step


def restore_three(executable: Path, environment: dict, appearance: str, frames: Path | None,
                  paths: list[Path]) -> dict:
    """(b) No argument: three tabs, the second active on line 3. (c) The third is read on a click."""
    process, window = started(executable, environment, keep_session=True)
    try:
        step = {"restored": expect_band(window, appearance, 3, 1, "the tabs came back")}
        assert step["restored"]["title"] == f"{paths[1].name} - NeNe Nib", step["restored"]
        step["caret"] = caret_row(window, appearance)
        assert step["caret"]["currentRows"] == [2], step["caret"]
        assert step["caret"]["caretInColumnOne"] == [2], step["caret"]
        snapshot(frames, window, "restoreBack")
        click_tab(window, 3, 2)
        step["third"] = expect_band(window, appearance, 3, 2, "the third tab clicked")
        assert step["third"]["title"] == f"{paths[2].name} - NeNe Nib", step["third"]
        snapshot(frames, window, "restoreThird")
        step["closeExitCode"] = closed_cleanly(window, process)
    finally:
        stop(process)
    return step


def restore_missing(executable: Path, environment: dict, appearance: str, frames: Path | None,
                    paths: list[Path]) -> dict:
    """(d) The first file deleted: clicking its tab drops it and writes one notice line."""
    paths[0].unlink()
    process, window = started(executable, environment, keep_session=True)
    try:
        step = {"restored": expect_band(window, appearance, 3, 2, "the tabs came back again")}
        step["statusInkBefore"] = status_ink(window, appearance)
        click_tab(window, 3, 0)
        step["dropped"] = expect_band(window, appearance, 2, 1, "the missing tab clicked")
        assert step["dropped"]["title"] == f"{paths[2].name} - NeNe Nib", step["dropped"]
        step["statusInkAfter"] = status_ink(window, appearance)
        step["noticeSeenInPng"] = "restoreMissing.png: 開けませんでした: " + paths[0].name
        snapshot(frames, window, "restoreMissing")
        step["closeExitCode"] = closed_cleanly(window, process)
    finally:
        stop(process)
    return step


def restore_with_argument(executable: Path, environment: dict, appearance: str,
                          paths: list[Path]) -> dict:
    """(e) One file argument with the list kept: only that file opens (D24)."""
    process, window = started(executable, environment, [str(paths[1])], keep_session=True)
    try:
        step = {"opened": expect_band(window, appearance, 1, 0, "one file argument")}
        assert step["opened"]["title"] == f"{paths[1].name} - NeNe Nib", step["opened"]
        step["closeExitCode"] = closed_cleanly(window, process)
    finally:
        stop(process)
    return step


# 格子（Issue #546）。巨大な行を text で組み直すと秒の単位なので、待ちは速さの道具と同じ長さ。
GRID_SECONDS = 120.0
VK_END = 0x23
VK_HOME = 0x24
# src/core/StatusBarLayout.cpp の display_gap_dips / display_width_dips。印は最初の項目の左。
DISPLAY_GAP_DIPS = 2
DISPLAY_WIDTH_DIPS = 24


def display_mark_box(width: int, height: int, dpi: int) -> tuple:
    """The `grid` mark left of the first status item, mirroring core::status_bar_layout."""
    item = status_item_box(width, height, dpi, 0)
    return (item[0] - to_pixels(DISPLAY_GAP_DIPS + DISPLAY_WIDTH_DIPS, dpi), item[1],
            item[0] - to_pixels(DISPLAY_GAP_DIPS, dpi), item[3])


def grid_look(pixels: bytes, size: tuple, appearance: str) -> dict:
    """The mark's ink and the right edge of the ink of every fully visible body row."""
    width, height, dpi, body = size
    grounds = [list(STATUS_BAND[appearance])]
    row_grounds = [list(PALETTE[appearance]), list(CURRENT_LINE[appearance]), list(ACCENT)]
    rights = []
    for index in range(body["visibleLines"]):
        top = body["firstRowTop"] + body["lineHeight"] * index
        rights.append(ink_right(pixels, width, (body["gutter"], top, width, top + body["lineHeight"]),
                                row_grounds))
    return {"mark": ink(pixels, width, display_mark_box(width, height, dpi), grounds),
            "rowRights": rights}


def grid_rows_filled(look: dict, body: dict) -> bool:
    """Every visible row holds ink and their right edges stay within one line height (a few cells)."""
    rights = look["rowRights"]
    return bool(rights) and min(rights) > body["gutter"] and max(rights) - min(rights) <= body["lineHeight"]


def grid_step(window, before: bytes, size: tuple, frames: Path | None, name: str,
              seconds: float = 8.0) -> tuple[bytes, bool]:
    """Wait for the frame after the posted keys; save <name>.png and say whether it changed."""
    measure_speed.await_quiet(window, seconds)
    after = await_new_frame(window, before, size[:2], seconds)
    snapshot(frames, window, name)
    return after, after != before


def grid_moves(window, opened: bytes, size: tuple, frames: Path | None) -> dict:
    """End and Home in the ordinary mode, the Vim toggle, j and k, and a click in the third row."""
    width, height, dpi, body = size
    record = {}
    press(window, VK_END)
    ended, record["endChanged"] = grid_step(window, opened, size, frames, "gridEnd")
    press(window, VK_HOME)
    homed, record["homeChanged"] = grid_step(window, ended, size, frames, "gridHome")
    record["homeReturned"] = homed == opened
    toggle = toggle_points(width, height, dpi)
    click(window, toggle["vim"][0], toggle["vim"][1])
    vim, _ = grid_step(window, homed, size, frames, "gridVim")
    write_text(window, "j")
    moved, record["jChanged"] = grid_step(window, vim, size, frames, "gridVimJ", seconds=2.0)
    write_text(window, "k")
    moved, record["kChanged"] = grid_step(window, moved, size, frames, "gridVimK", seconds=2.0)
    click(window, body["gutter"] + to_pixels(80, dpi), row_middle(body, 2))
    clicked, record["clickChanged"] = grid_step(window, moved, size, frames, "gridClick")
    record["last"] = clicked
    return record


# split（Issue #683・ADR 0148）。境界の幅は src/core/PaneLayouts.cpp の divider_dips、色は core の
# 既定のテーマの panel_border（src/core/BuiltinTheme.hpp・採用案の境界の案 A）。
DIVIDER_DIPS = 1
PANEL_BORDER = {"light": (0xD5, 0xD9, 0xE0), "dark": (0x48, 0x43, 0x45)}
# 操作中の枠の印（#2233・ADR 0148 の 2026-12-10 の追補）。値は src/core/PaneEmphasis.hpp の
# pane_line_dips（操作中の枠の帯の上端に accent で引く線の太さ）と pane_veil_alpha（受け身の本文の枠の
# 帯に background を重ねる濃さ・255 分の 64）。重ねた色は Direct2D の丸めで各成分 ±1 ずれる。
PANE_LINE_DIPS = 2
PANE_VEIL_ALPHA = 64
PANE_VEIL_TOLERANCE = 1
VK_F6 = 0x75
VK_OEM_5 = 0xDC
VK_OEM_102 = 0xE2
# JIS 配列の ¥ と ろ、US 配列の \ の走査コード（調査 §8）。今の配列の鍵盤の表でどの仮想キーに
# 写るかを記録する（判定はしない）。
YEN_SCAN = 0x7D
RO_SCAN = 0x73
US_BACKSLASH_SCAN = 0x2B
MAPVK_VSC_TO_VK_EX = 3


def backslash_keys() -> dict:
    """The virtual keys the JIS ¥ and ろ and the US backslash scan codes give in this thread's
    keyboard layout (0x00 when the layout's keyboard table has no such key)."""
    user.GetKeyboardLayout.restype = c.c_void_p
    user.MapVirtualKeyExW.argtypes = [w.UINT, w.UINT, c.c_void_p]
    user.MapVirtualKeyExW.restype = w.UINT
    layout = user.GetKeyboardLayout(0)
    return {"layout": f"{(layout or 0) & 0xFFFFFFFF:08X}",
            "yen": f"0x{user.MapVirtualKeyExW(YEN_SCAN, MAPVK_VSC_TO_VK_EX, layout):02X}",
            "ro": f"0x{user.MapVirtualKeyExW(RO_SCAN, MAPVK_VSC_TO_VK_EX, layout):02X}",
            "usBackslash":
                f"0x{user.MapVirtualKeyExW(US_BACKSLASH_SCAN, MAPVK_VSC_TO_VK_EX, layout):02X}",
            "mapped": {"VK_OEM_5": "0xDC", "VK_OEM_102": "0xE2"}}


def veiled(colour: list, ground: tuple) -> list:
    """colour under the passive pane's veil: ground over it at PANE_VEIL_ALPHA / 255."""
    return [(value * (255 - PANE_VEIL_ALPHA) + base * PANE_VEIL_ALPHA) / 255
            for value, base in zip(colour, ground)]


def veiled_rows(pixels: bytes, width: int, box: tuple, shift: int, ground: tuple) -> dict:
    """Compare box in the active pane with the same box shift pixels to the right in the passive
    pane: every passive pixel is the active one under the veil (±PANE_VEIL_TOLERANCE), and the
    pixels with ink (not the ground) sit at the same places in both panes."""
    left, top, right, bottom = box
    unveiled, ink_left, ink_right, ink_apart = 0, 0, 0, 0
    passive_ground = veiled(list(ground), ground)
    for y in range(top, bottom):
        for x in range(left, right):
            active, passive = pixel(pixels, width, x, y), pixel(pixels, width, x + shift, y)
            if any(abs(value - expected) > PANE_VEIL_TOLERANCE
                   for value, expected in zip(passive, veiled(active, ground))):
                unveiled += 1
            has_ink = (active != list(ground),
                       any(abs(value - expected) > PANE_VEIL_TOLERANCE
                           for value, expected in zip(passive, passive_ground)))
            ink_left += has_ink[0]
            ink_right += has_ink[1]
            ink_apart += has_ink[0] != has_ink[1]
    return {"unveiledPixels": unveiled, "inkActive": ink_left, "inkPassive": ink_right,
            "inkApart": ink_apart}


def pane_line_accent(pixels: bytes, width: int, dpi: int, band: tuple) -> int:
    """Accent pixels along the top edge of a pane's band: the active pane's line (#2233) is
    PANE_LINE_DIPS thick there and a whole band wide."""
    left, top, right, _ = band
    return accent_count(pixels, width, (left, top, right, top + max(to_pixels(PANE_LINE_DIPS, dpi), 1)))


def pane_lines(pixels: bytes, width: int, dpi: int, bands: list) -> list:
    """For each pane band: whether the active pane's line covers its top edge."""
    full = [(band[2] - band[0]) * max(to_pixels(PANE_LINE_DIPS, dpi), 1) for band in bands]
    return [pane_line_accent(pixels, width, dpi, band) == area for band, area in zip(bands, full)]


def box_changed(before: bytes, after: bytes, width: int, box: tuple) -> bool:
    left, top, right, bottom = box
    return any(before[(y * width + left) * 4:(y * width + right) * 4]
               != after[(y * width + left) * 4:(y * width + right) * 4] for y in range(top, bottom))


def divider_colours(pixels: bytes, width: int, divider: tuple) -> list:
    """The colours along the middle of the divider (a vertical one at its middle row, a
    horizontal one at its middle column), each listed once."""
    left, top, right, bottom = divider
    points = ([(x, (top + bottom) // 2) for x in range(left, right)] if right - left < bottom - top
              else [((left + right) // 2, y) for y in range(top, bottom)])
    return sorted({tuple(pixel(pixels, width, x, y)) for x, y in points})


def pane_body_box(body: dict, rows: int) -> tuple:
    return (body["bandLeft"], body["firstRowTop"], body["bandRight"],
            body["firstRowTop"] + body["lineHeight"] * rows)


def pane_row_box(body: dict, row: int) -> tuple:
    top = body["firstRowTop"] + body["lineHeight"] * row
    return (body["bandLeft"], top, body["bandRight"], top + body["lineHeight"])


def split_regions(width: int, height: int, dpi: int, split: str) -> dict:
    """The regions of split-<layout>-frames.json (compare-frames.py --regions): title, body0, body1,
    divider, status. Physical pixels in client coordinates, never overlapping."""
    bands, divider = pane_bands(width, height, dpi, split)
    status = max(height - to_pixels(STATUS_BAR_DIPS, dpi), 0)

    def box(rect: tuple) -> dict:
        return {"x": rect[0], "y": rect[1], "w": rect[2] - rect[0], "h": rect[3] - rect[1]}

    regions = {"title": {"x": 0, "y": 0, "w": width, "h": bands[0][1]},
               "status": {"x": 0, "y": status, "w": width, "h": height - status}}
    regions.update({f"body{index}": box(band) for index, band in enumerate(bands)})
    if divider is not None:
        regions["divider"] = box(divider)
    return regions


def split_chord(window, before: bytes, size: tuple, frames: Path | None, name: str,
                chord: tuple) -> bytes:
    """Send one chord through SendInput, wait for the settled frame and save <name>.png."""
    tab_chord(window, *chord)
    after = await_new_frame(window, before, size)
    snapshot(frames, window, name)
    return after


def split_posted(window, before: bytes, size: tuple, frames: Path | None, name: str) -> bytes:
    after = await_new_frame(window, before, size)
    snapshot(frames, window, name)
    return after


def drive_split(window, appearance: str, frames: Path | None) -> dict:
    """The steps of verify_split on one window, in the ordinary mode."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    size = (width, height)
    record: dict = {"backslashKeys": backslash_keys()}
    start_frame = capture(window, width, height)
    write_text(window, "one")
    press(window, VK_RETURN)
    write_text(window, "two")
    press(window, VK_RETURN)
    write_text(window, "three")
    typed = split_posted(window, start_frame, size, frames, "splitStart")
    vertical = split_chord(window, typed, size, frames, "splitVertical",
                           ([VK_CONTROL], VK_OEM_5))
    left, right = (body_points(width, height, dpi, split="vertical", pane=index) for index in (0, 1))
    _, divider = pane_bands(width, height, dpi, "vertical")
    record["verticalDivider"] = divider_colours(vertical, width, divider)
    assert record["verticalDivider"] == [PANEL_BORDER[appearance]], record["verticalDivider"]
    # キャレットから離れた 2 行は、受け身の右の枠では左の画素に幕を重ねた色で、字の在る所が同じ
    # （#2233 の幕・同じ文書の 2 枠）。操作中の左の枠だけが上端に線を持つ。
    bands, _ = pane_bands(width, height, dpi, "vertical")
    rows = (left["contentLeft"], left["firstRowTop"], left["bandRight"],
            left["firstRowTop"] + left["lineHeight"] * 2)
    record["rowsVeiled"] = veiled_rows(vertical, width, rows,
                                       right["contentLeft"] - left["contentLeft"],
                                       PALETTE[appearance])
    assert record["rowsVeiled"]["unveiledPixels"] == 0, record["rowsVeiled"]
    assert record["rowsVeiled"]["inkActive"] > 0, record["rowsVeiled"]
    assert record["rowsVeiled"]["inkApart"] == 0, record["rowsVeiled"]
    record["verticalLine"] = pane_lines(vertical, width, dpi, bands)
    assert record["verticalLine"] == [True, False], record["verticalLine"]
    write_text(window, "a")
    typed_split = split_posted(window, vertical, size, frames, "splitTyped")
    caret_row = (right["contentLeft"], left["firstRowTop"] + left["lineHeight"] * 2,
                 right["bandRight"], left["firstRowTop"] + left["lineHeight"] * 3)
    record["otherPaneFollowed"] = box_changed(vertical, typed_split, width, caret_row)
    assert record["otherPaneFollowed"], "typing in the left pane left the right pane unchanged"
    press(window, VK_F6)
    switched = split_posted(window, typed_split, size, frames, "splitSwitched")
    record["switchedAccent"] = [accent_count(switched, width, pane_body_box(pane, 3))
                                for pane in (left, right)]
    assert record["switchedAccent"][0] == 0 and record["switchedAccent"][1] > 0, record
    record["switchedLine"] = pane_lines(switched, width, dpi, bands)
    assert record["switchedLine"] == [False, True], record["switchedLine"]
    click(window, left["contentLeft"] + to_pixels(4, dpi), row_middle(left, 0))
    clicked = split_posted(window, switched, size, frames, "splitClicked")
    record["clickedAccent"] = [accent_count(clicked, width, pane_body_box(pane, 3))
                               for pane in (left, right)]
    assert record["clickedAccent"][0] > 0 and record["clickedAccent"][1] == 0, record
    record["clickedLine"] = pane_lines(clicked, width, dpi, bands)
    assert record["clickedLine"] == [True, False], record["clickedLine"]
    closed = split_chord(window, clicked, size, frames, "splitClosed",
                         ([VK_CONTROL, VK_SHIFT], VK_F4))
    record["closedDivider"] = divider_colours(closed, width, divider)
    assert PANEL_BORDER[appearance] not in record["closedDivider"], record["closedDivider"]
    # Ctrl+Shift+F4 は操作中の枠（左・キャレットは 1 行目）を閉じ、右の枠の表示（キャレットは
    # 3 行目の末尾）が残る（ADR 0148 の決定 5）。
    whole = body_points(width, height, dpi)
    record["closedCaretRows"] = [accent_count(closed, width, pane_row_box(whole, row))
                                 for row in (0, 2)]
    assert record["closedCaretRows"][0] == 0 and record["closedCaretRows"][1] > 0, record
    horizontal = split_chord(window, closed, size, frames, "splitHorizontal",
                             ([VK_CONTROL, VK_SHIFT], VK_OEM_102))
    _, across = pane_bands(width, height, dpi, "horizontal")
    record["horizontalDivider"] = divider_colours(horizontal, width, across)
    assert record["horizontalDivider"] == [PANEL_BORDER[appearance]], record["horizontalDivider"]
    # Vim では操作中の枠がブロック、もう 1 つの枠が中空のブロック（採用案の案 A）。画は設計席が見る。
    toggle = toggle_points(width, height, dpi)
    click(window, toggle["vim"][0], toggle["vim"][1])
    vim = split_posted(window, horizontal, size, frames, "splitVim")
    top, bottom = (body_points(width, height, dpi, split="horizontal", pane=index)
                   for index in (0, 1))
    record["vimAccent"] = [accent_count(vim, width, pane_body_box(pane, 3)) for pane in (top, bottom)]
    assert record["vimAccent"][0] > 0 and record["vimAccent"][1] == 0, record["vimAccent"]
    for split in ("vertical", "horizontal") if frames is not None else ():
        (frames / f"split-{split}-frames.json").write_text(json.dumps(
            {"dpi": dpi, "size": {"w": width, "h": height},
             "regions": split_regions(width, height, dpi, split)}, indent=2) + "\n",
            encoding="utf-8")
    return record


def verify_split(executable: Path, environment: dict, appearance: str, frames: Path | None) -> dict:
    """Issue #683: the split keys, the two panes' drawing and a click into the other pane."""
    process, window, _ = start(executable, environment)
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        try:
            record = {"driven": True, **drive_split(window, appearance, frames)}
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the split keys stay in the unit tests"}
        close(window)
        record["closeConfirmationDismissed"] = dismiss_dialog(process, IDNO)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


def verify_grid(executable: Path, environment: dict, appearance: str, output: Path,
                frames: Path | None) -> dict:
    """Issue #546: the 16 MiB one-line document opens as the grid after the question (ADR 0140)."""
    folder = output.parents[0] / "speed"
    folder.mkdir(parents=True, exist_ok=True)
    document = measure_speed.giant_line_document(folder)
    process, window, _ = start(executable, environment, [str(document)], seconds=GRID_SECONDS)
    record: dict = {}
    try:
        record["asked"] = answer_question(process, True, seconds=GRID_SECONDS)
        assert record["asked"], "opening the 16 MiB line did not ask about the grid"
        raise_window(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        dpi = user.GetDpiForWindow(window)
        size = (width, height, dpi, body_points(width, height, dpi))
        assert_uncovered(window)
        opened, _ = grid_step(window, b"", size, frames, "gridOpen", seconds=GRID_SECONDS)
        record["open"] = grid_look(opened, size, appearance)
        assert record["open"]["mark"] > 0, "the grid shows no mark on the status bar"
        assert grid_rows_filled(record["open"], size[3]), f"grid rows {record['open']['rowRights']}"
        moves = grid_moves(window, opened, size, frames)
        clicked = moves.pop("last")
        record["moves"] = moves
        assert moves["endChanged"] and moves["homeReturned"] and moves["clickChanged"], moves
        assert not moves["jChanged"] and not moves["kChanged"], "j or k moved on a one-line document"
        send_key_sequence(window, ":set display=text<CR>")
        text, _ = grid_step(window, clicked, size, frames, "gridText", seconds=GRID_SECONDS)
        record["text"] = grid_look(text, size, appearance)
        assert record["text"]["mark"] == 0, "`:set display=text` left the grid mark"
        send_key_sequence(window, ":set display=grid<CR>")
        back, _ = grid_step(window, text, size, frames, "gridBack", seconds=GRID_SECONDS)
        record["back"] = grid_look(back, size, appearance)
        assert record["back"]["mark"] > 0, "`:set display=grid` did not bring the mark back"
        close(window)
        record["exitCode"] = process.wait(timeout=GRID_SECONDS)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


# text の表示の巨大な行（Issue #547・ADR 0139）。src/ui/win32/Direct2DRenderer.cpp の
# gutter_padding_dips（印はその幅に右寄せ）。
GIANT_MARK_DIPS = 16
VK_RIGHT = 0x27


def accent_near(value: list) -> bool:
    """A pixel close to the accent: the mark is one small glyph whose edges are blended."""
    return sum(abs(channel - wanted) for channel, wanted in zip(value, ACCENT)) <= 90


def giant_text_look(pixels: bytes, size: tuple, appearance: str) -> dict:
    """The mark in the gutter of row 0, the ink of rows 0 and 1, and where the caret is on row 0."""
    width, height, dpi, body = size
    top = body["firstRowTop"]
    bottom = top + body["lineHeight"]
    mark = (body["gutter"] - to_pixels(GIANT_MARK_DIPS, dpi), top, body["gutter"], bottom)
    grounds = [list(PALETTE[appearance]), list(CURRENT_LINE[appearance])]
    row = (body["contentLeft"], top, width - 2, bottom)
    below = (body["contentLeft"], bottom, width - 2, bottom + body["lineHeight"])
    # 行末のキャレットは位置解決が右端の 3 画素の内に置く（普通の行と同じ）ので、右端まで見る。
    accents = [x for y in range(top, bottom) for x in range(row[0], width)
               if pixel(pixels, width, x, y) == list(ACCENT)]
    return {"markAccent": sum(1 for value in box_pixels(pixels, width, mark) if accent_near(value)),
            "rowRight": ink_right(pixels, width, row, grounds + [list(ACCENT)]),
            # 縦棒のキャレットは行の下へ 1 画素はみ出すことがあるので、accent は地に数える。
            "belowInk": ink(pixels, width, below, grounds + [list(ACCENT)]),
            "caretLeft": min(accents) if accents else None,
            "caretRight": max(accents) if accents else None,
            "contentLeft": body["contentLeft"], "width": width}


def giant_text_moves(window, opened: bytes, size: tuple, frames: Path | None,
                     appearance: str) -> dict:
    """End, Home, 30 right arrows and typing in the ordinary mode, then Vim $, 0 and w."""
    width, height, dpi, _ = size
    record = {}
    press(window, VK_END)
    ended, record["endChanged"] = grid_step(window, opened, size, frames, "giantEnd")
    record["end"] = giant_text_look(ended, size, appearance)
    press(window, VK_HOME)
    homed, _ = grid_step(window, ended, size, frames, "giantHome")
    record["homeReturned"] = homed == opened
    press(window, VK_RIGHT, 30)
    right, record["rightChanged"] = grid_step(window, homed, size, frames, "giantRight")
    record["right"] = giant_text_look(right, size, appearance)
    write_text(window, "ABC")
    typed, record["typedChanged"] = grid_step(window, right, size, frames, "giantTyped")
    toggle = toggle_points(width, height, dpi)
    click(window, toggle["vim"][0], toggle["vim"][1])
    vim, _ = grid_step(window, typed, size, frames, "giantVim")
    previous = vim
    for keys, name in (("$", "giantVimDollar"), ("0", "giantVimZero"), ("w", "giantVimW")):
        write_text(window, keys)
        previous, record[f"{name}Changed"] = grid_step(window, previous, size, frames, name)
        record[name] = giant_text_look(previous, size, appearance)
    return record


def verify_giant_text(executable: Path, environment: dict, appearance: str, output: Path,
                      frames: Path | None) -> dict:
    """Issue #547: the 16 MiB one-line document stays text after the question (ADR 0139)."""
    folder = output.parents[0] / "speed"
    folder.mkdir(parents=True, exist_ok=True)
    document = measure_speed.giant_line_document(folder)
    process, window, _ = start(executable, environment, [str(document)], seconds=GRID_SECONDS)
    record: dict = {}
    try:
        record["asked"] = answer_question(process, False, seconds=GRID_SECONDS)
        assert record["asked"], "opening the 16 MiB line did not ask about the grid"
        raise_window(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        dpi = user.GetDpiForWindow(window)
        size = (width, height, dpi, body_points(width, height, dpi))
        assert_uncovered(window)
        opened, _ = grid_step(window, b"", size, frames, "giantOpen", seconds=GRID_SECONDS)
        record["open"] = giant_text_look(opened, size, appearance)
        assert record["open"]["markAccent"] > 0, "the gutter shows no giant mark"
        assert record["open"]["rowRight"] > width * 3 // 4, f"row 0 is not filled {record['open']}"
        assert record["open"]["belowInk"] == 0, "the giant line took more than one screen row"
        moves = giant_text_moves(window, opened, size, frames, appearance)
        record["moves"] = moves
        end = moves["end"]
        assert moves["endChanged"] and end["caretRight"] is not None, "End showed no caret"
        assert end["caretRight"] > width // 2, f"End did not put the caret on the right {end}"
        assert moves["homeReturned"], "Home did not bring back the opened picture"
        assert moves["rightChanged"] and moves["typedChanged"], moves
        for name in ("giantVimDollar", "giantVimZero", "giantVimW"):
            assert moves[f"{name}Changed"] and moves[name]["caretLeft"] is not None, (name, moves[name])
        assert moves["giantVimDollar"]["caretRight"] > width // 2, moves["giantVimDollar"]
        assert moves["giantVimZero"]["caretLeft"] < moves["giantVimW"]["caretLeft"], moves
        close(window)
        record["closeConfirmationDismissed"] = dismiss_dialog(process, IDNO)
        record["exitCode"] = process.wait(timeout=GRID_SECONDS)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


def verify_restore(executable: Path, environment: dict, appearance: str, output: Path,
                   frames: Path | None) -> dict:
    """Issue #253: the previous tabs come back (ADR 0059 decisions 5 and 6, D24 to D27).

    Four launches on one profile, all driven by posted messages (no real keys, no foreground):
    remember three tabs, start without arguments and click the third, delete the first file and
    click its tab, then start with one file argument.
    """
    paths = write_restore_documents(output)
    return {
        "remembered": remember_three(executable, environment, appearance, paths),
        "restored": restore_three(executable, environment, appearance, frames, paths),
        "missing": restore_missing(executable, environment, appearance, frames, paths),
        "argument": restore_with_argument(executable, environment, appearance, paths),
    }


AUTOSAVE_TEXT = "autosaved body"
AUTOSAVE_QUESTION = "前回の未保存の編集が残っています。戻しますか。"


def autosave_root(environment: dict) -> Path:
    return Path(environment["LOCALAPPDATA"]) / "NeNeNib" / "autosave"


def process_folders(root: Path, pid: int) -> list[Path]:
    """The autosave folders of one process: the worker names its folder by the pid and the
    process creation time, "<pid>-<created>" in hex, and by "<pid>" alone only when the creation
    time cannot be read (#1634・ADR 0137 の 2026-11-13 の追補・AutosaveFolder.cpp の folder_text)."""
    if not root.is_dir():
        return []
    return [folder for folder in sorted(root.iterdir()) if folder.is_dir()
            and (folder.name == f"{pid:x}" or folder.name.startswith(f"{pid:x}-"))]


def await_autosaved(root: Path, pid: int, text: str, seconds: float = 5.0) -> tuple[str, list[str]]:
    """The process's folder and the names of its bodies that hold exactly the text, once the
    worker wrote one; ("", []) when none came."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        for folder in process_folders(root, pid):
            found = [body.name for body in sorted(folder.glob("*.body"))
                     if body.read_bytes() == text.encode("utf-8")]
            if found and (folder / "autosave.v1").is_file():
                return folder.name, found
        time.sleep(0.05)
    return "", []


def autosave_and_kill(executable: Path, environment: dict) -> dict:
    """(a) Type into the empty untitled tab, send the tick, see the body written, then kill."""
    process, window = started(executable, environment, keep_session=False)
    root = autosave_root(environment)
    try:
        step = {"askedOnCleanStart": bool(await_dialog(process, 0.5))}
        assert not step["askedOnCleanStart"], "a clean profile asked about remnants"
        write_text(window, AUTOSAVE_TEXT)
        time.sleep(TAB_SETTLE_SECONDS)
        tick_autosave(window)
        step["folder"], step["bodies"] = await_autosaved(root, process.pid, AUTOSAVE_TEXT)
        assert step["bodies"], f"the tick wrote no body holding the typed text into {root}"
        process.kill()
        step["killExitCode"] = process.wait(timeout=5)
    finally:
        stop(process)
    step["remnantLeft"] = (root / step["folder"]).is_dir()
    assert step["remnantLeft"], "killing the process removed its autosave folder"
    return step


def restore_after_kill(executable: Path, environment: dict, appearance: str,
                       frames: Path | None, killed: str) -> dict:
    """(b) Start again: the question comes once, yes brings the body back as an unsaved tab."""
    process, window = started(executable, environment, keep_session=True)
    root = autosave_root(environment)
    try:
        dialog = await_dialog(process)
        step = {"asked": bool(dialog), "question": dialog_text(dialog) if dialog else ""}
        assert step["question"] == AUTOSAVE_QUESTION, step
        assert dismiss_dialog(process, IDYES)
        time.sleep(TAB_SETTLE_SECONDS)
        step["restored"] = expect_band(window, appearance, 2, 1, "the remnant came back")
        step["remnantForgotten"] = not (root / killed).exists()
        assert step["remnantForgotten"], "the restored remnant was not forgotten"
        snapshot(frames, window, "autosaveRestored")
        # 戻った本文は未保存のタブなので、次の合図がこのプロセスの退避として同じ本文を書く。
        tick_autosave(window)
        _, step["bodiesAgain"] = await_autosaved(root, process.pid, AUTOSAVE_TEXT)
        assert step["bodiesAgain"], "the restored tab does not hold the typed text"
        close(window)
        step["unsavedConfirmationDismissed"] = dismiss_dialog(process, IDNO)
        assert step["unsavedConfirmationDismissed"], "the restored tab was not unsaved"
        step["closeExitCode"] = process.wait(timeout=5)
        assert step["closeExitCode"] == 0, step["closeExitCode"]
    finally:
        stop(process)
    step["foldersAfterClose"] = sorted(path.name for path in root.iterdir()) if root.is_dir() else []
    assert not step["foldersAfterClose"], "closing normally left autosave folders behind"
    return step


def declined_then_restarted(executable: Path, environment: dict) -> dict:
    """(c) Type, store, close and answer no: the next start asks nothing (ADR 0137 decision 5)."""
    process, window = started(executable, environment, keep_session=False)
    root = autosave_root(environment)
    try:
        step = {"askedOnStart": bool(await_dialog(process, 0.5))}
        assert not step["askedOnStart"], "a start after a clean close asked about remnants"
        write_text(window, AUTOSAVE_TEXT)
        time.sleep(TAB_SETTLE_SECONDS)
        tick_autosave(window)
        _, step["bodies"] = await_autosaved(root, process.pid, AUTOSAVE_TEXT)
        assert step["bodies"], "the tick wrote no body before closing"
        close(window)
        step["answeredNo"] = dismiss_dialog(process, IDNO)
        assert step["answeredNo"], "closing an unsaved tab did not ask to save"
        step["closeExitCode"] = process.wait(timeout=5)
        assert step["closeExitCode"] == 0, step["closeExitCode"]
    finally:
        stop(process)
    step["foldersAfterNo"] = sorted(path.name for path in root.iterdir()) if root.is_dir() else []
    assert not step["foldersAfterNo"], "answering no left autosave folders behind"
    process, _ = started(executable, environment, keep_session=False)
    try:
        step["askedAfterNo"] = bool(await_dialog(process, 1.0))
        assert not step["askedAfterNo"], "the start after answering no asked about remnants"
    finally:
        stop(process)
    return step


def verify_autosave(executable: Path, environment: dict, appearance: str,
                    frames: Path | None) -> dict:
    """Issue #515: autosave every 30 seconds and the startup question (ADR 0137 decisions 1 and 6).

    Two launches on one profile: type, post the autosave WM_TIMER instead of waiting 30 seconds,
    kill the process (TerminateProcess), then start again, answer yes and find the body back.
    A third launch closes an unsaved tab with "no" and the start after it asks nothing.
    """
    killed = autosave_and_kill(executable, environment)
    return {"killed": killed,
            "restored": restore_after_kill(executable, environment, appearance, frames,
                                           killed["folder"]),
            "declined": declined_then_restarted(executable, environment)}


def await_new_frame(window, before: bytes, size: tuple, seconds: float = 8.0) -> bytes:
    """Capture until the picture has changed and holds still for one more capture (await_ink's way).

    Drawing is one WM_PAINT after the posted messages drain, so a changed picture that repeats is
    the settled frame. Keys that change nothing hand back the unchanged picture at the deadline.
    """
    width, height = size
    deadline = time.monotonic() + seconds
    previous = before
    while True:
        time.sleep(0.1)
        pixels = capture(window, width, height)
        if (pixels != before and pixels == previous) or time.monotonic() > deadline:
            return pixels
        previous = pixels


def summarize_measure(report: Path) -> dict:
    """Read the --measure milestones back: were the keys received, and was a frame presented after.

    Issue #140: tells "the keys never reached the window" from "they arrived but nothing was
    drawn". Times are ms from window_shown, on the QPC clock the editor stamps with.
    """
    if not report.exists():
        return {"written": False}
    marks = json.loads(report.read_text(encoding="utf-8"))["marks"]

    def times(name: str) -> list[float]:
        return [mark["qpcMicroseconds"] / 1000 for mark in marks if mark["milestone"] == name]

    shown = times("window_shown")
    inputs = times("input_received")
    presented = times("frame_presented")
    adopted = times("device_adopted")
    origin = shown[0] if shown else 0.0

    def since(moments: list[float], index: int) -> float | None:
        return round(moments[index] - origin, 1) if moments else None

    return {"written": True, "inputReceived": len(inputs), "framePresented": len(presented),
            "firstFrameMs": since(presented, 0), "firstInputMs": since(inputs, 0),
            "lastInputMs": since(inputs, -1), "lastFrameMs": since(presented, -1),
            "framesAfterLastInput": sum(1 for moment in presented
                                        if inputs and moment > inputs[-1]),
            # ADR 0132: 鍵は差し替えの後に打つので、本窓の本物の device で描かれる。
            "deviceAdoptedMs": since(adopted, 0),
            "inputsBeforeAdoption": sum(1 for moment in inputs
                                        if adopted and moment < adopted[0])}


def drive_keys(executable: Path, environment: dict, frames: Path, keys: str,
               opened: Path | None = None, vim: bool = False) -> dict:
    """--keys: before.png, the keys through the posted-message path, after.png, frames.json."""
    steps = parse_keys(keys)
    # 節目を measure.json に落とし、鍵が届いたかと描かれたかを frames.json に写す（Issue #140）。
    report = frames / "measure.json"
    report.unlink(missing_ok=True)
    # --open は起動引数でファイルを開いてから撮る（Issue #117: `\r` を含む行は鍵では打てない）。
    process, window, _ = start(executable, environment,
                               ["--measure", str(report),
                                *([str(opened)] if opened is not None else [])])
    try:
        raise_window(window)
        time.sleep(0.4)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        dpi = user.GetDpiForWindow(window)
        body = body_points(width, height, dpi)
        top = to_pixels(TITLE_BAR_DIPS, dpi)
        if vim:
            # --vim は verify_vim と同じにトグルを押して Vim NORMAL から撮る（Issue #151）。
            toggle = toggle_points(width, height, dpi)
            click(window, toggle["vim"][0], toggle["vim"][1])
            time.sleep(0.5)
        # 撮るたびに窓の面が自分のものかを確かめる。別の窓が覆っていたら撮らずに記録する（Issue #140）。
        # 鍵は本窓に本物の device で描く（ADR 0132）。差し替えて子窓が無くなってから撮る。
        cover_gone = await_cover_gone(window)
        assert cover_gone, "the WARP cover child is still over the window before the keys"
        try:
            before = capture(window, width, height)
            write_png(frames / "before.png", width, height, before)
            send_key_sequence(window, keys)
            after = await_new_frame(window, before, (width, height))
            write_png(frames / "after.png", width, height, after)
        except WindowCovered as cover:
            record = {"keys": keys, "steps": len(steps), "changed": False, "covered": True,
                      "coveredBy": cover.report(), "dpi": dpi, "size": {"w": width, "h": height}}
            close(window)
            dismiss_dialog(process, IDNO)
            process.wait(timeout=5)
            record["measure"] = summarize_measure(report)
            (frames / "frames.json").write_text(json.dumps(record, indent=2) + "\n",
                                                encoding="utf-8")
            return record
        band_top = max(height - to_pixels(STATUS_BAR_DIPS, dpi), 0)  # core::status_bar_layout と同じ
        body_box = {"x": 0, "y": top, "w": width, "h": body["bandBottom"] - top}
        # 期待してよい差分の領域（Issue #131 の訂正）。物理画素・クライアント座標で、重ならない。
        regions = {"title": {"x": 0, "y": 0, "w": width, "h": top}, "body": body_box,
                   "status": {"x": 0, "y": band_top, "w": width, "h": height - band_top}}
        # 鍵が届かず 8 秒の期限で同じ画が返った回を「期待どおり」に見せない（訂正 2）。
        changed = compare_frames.frames_changed(before, after)
        # 「通常 | Vim」のどちらの側がアクセントの面か。<C-S-Space> で入れ替わる（D61・Issue #771）。
        toggle_points_now = toggle_points(width, height, dpi)
        record = {"before": "before.png", "after": "after.png", "keys": keys, "steps": len(steps),
                  "changed": changed, "covered": False, "body": body_box, "regions": regions,
                  "toggle": {"before": accented_half(before, width, toggle_points_now),
                             "after": accented_half(after, width, toggle_points_now)},
                  "coverGoneBeforeKeys": cover_gone, "dpi": dpi,
                  "size": {"w": width, "h": height}}
        close(window)
        # 鍵が本文を変えていれば未保存の確認が出る。変えていなければ何も出ずにそのまま閉じる。
        dismiss_dialog(process, IDNO)
        process.wait(timeout=5)
        # 節目の書き出しは終了時なので、閉じてから読む（Issue #140）。
        record["measure"] = summarize_measure(report)
        (frames / "frames.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
        return record
    finally:
        stop(process)


# src/core/PaletteLayout.cpp の DIP と行の上限（core::palette_row_limit）。選択の面は行の内側 8 DIP から
# 描かれ、名前は 16 DIP から始まるので、行の左 12 DIP の点は選択の面か面の地だけを読む。
PALETTE_ROW_LIMIT = 8
PALETTE_SELECTION_PROBE_DIPS = 12
PALETTE_SETTLE_SECONDS = 0.6
# 組み込みの配色の数（ADR 0117）。面の行数の計算では上限 8 を超えていればよい。
PALETTE_SCHEMES = 125
VK_UP = 0x26
VK_P = 0x50
# 8 行の面が入る窓（上 96 + 見出し 52 + 8 行 × 40 + 足 34 + 下 44 DIP より高い）。
PALETTE_WINDOW_DIPS = (800, 600)
SWP_NOMOVE_NOZORDER = 0x0002 | 0x0004


def palette_rows(height: int, dpi: int, choices: int) -> list[int]:
    """The vertical middles of the visible rows, the same integer arithmetic as core::palette_layout."""
    margin = to_pixels(16, dpi)
    body_top = min(to_pixels(52, dpi), height)
    bottom = max(body_top, height - to_pixels(28, dpi) - margin)
    top = min(to_pixels(96, dpi), max(body_top, bottom - to_pixels(86, dpi)))
    header = min(to_pixels(52, dpi), bottom - top)
    footer = min(to_pixels(34, dpi), bottom - top - header)
    row = max(to_pixels(40, dpi), 1)
    count = min(max(choices, 1), (bottom - top - header - footer) // row, PALETTE_ROW_LIMIT)
    return [top + header + index * row + row // 2 for index in range(count)]


def palette_probe_x(width: int, dpi: int) -> int:
    margin = to_pixels(16, dpi)
    panel = max(min(to_pixels(640, dpi), width - margin * 2), 0)
    return max((width - panel) // 2, 0) + to_pixels(PALETTE_SELECTION_PROBE_DIPS, dpi)


def palette_look(window, frames: Path | None, name: str) -> dict:
    """The row that wears the selection face, and the body ground right of the panel."""
    time.sleep(PALETTE_SETTLE_SECONDS)
    assert_uncovered(window)
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    pixels = capture(window, width, height)
    snapshot(frames, window, name)
    x = palette_probe_x(width, dpi)
    faces = [tuple(pixel(pixels, width, x, y)) for y in palette_rows(height, dpi, PALETTE_SCHEMES)]
    odd = [index for index, face in enumerate(faces) if faces.count(face) == 1]
    ground_x, ground_y = body_ground_point(width, height, dpi)
    return {"rows": len(faces), "selected": odd[0] if len(odd) == 1 else None,
            "faces": [list(face) for face in faces],
            "ground": pixel(pixels, width, ground_x, ground_y)}


def await_palette_closed(window, seconds: float = 8.0) -> bool:
    """Capture until every palette row wears the body ground (await_ink's way): the palette closed.

    Issue #1201: Enter follows the typed query, and on a loaded Debug build the look read after
    PALETTE_SETTLE_SECONDS caught the palette still open on a partial query (two rows apart from the
    saved ground). False at the deadline."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    x = palette_probe_x(width, dpi)
    ground_x, ground_y = body_ground_point(width, height, dpi)
    deadline = time.monotonic() + seconds
    while True:
        pixels = capture(window, width, height)
        ground = tuple(pixel(pixels, width, ground_x, ground_y))
        if all(tuple(pixel(pixels, width, x, y)) == ground
               for y in palette_rows(height, dpi, PALETTE_SCHEMES)):
            return True
        if time.monotonic() > deadline:
            return False
        time.sleep(0.1)


def open_schemes(window) -> None:
    # 投げた WM_CHAR は入力の列（SendInput の鍵）より先に読まれるので、面が開いてから打つ。
    if not press_chord(window, VK_CONTROL, VK_P):
        raise ForegroundRefused("the window could not take the foreground")
    time.sleep(PALETTE_SETTLE_SECONDS)
    write_text(window, ":colorscheme ")


def enlarge_for_palette(window) -> None:
    """Give the palette its eight rows: the default window holds fewer (core::palette_layout)."""
    dpi = user.GetDpiForWindow(window)
    assert user.SetWindowPos(window, None, 0, 0, to_pixels(PALETTE_WINDOW_DIPS[0], dpi),
                             to_pixels(PALETTE_WINDOW_DIPS[1], dpi), SWP_NOMOVE_NOZORDER)


def drive_palette(window, appearance: str, frames: Path | None) -> dict:
    """Ctrl+P, `:colorscheme `, Up (wraps), Up x3, Esc, Ctrl+P twice, then Enter (ADR 0150)."""
    saved = list(PALETTE[appearance])
    open_schemes(window)
    steps = {"open": palette_look(window, frames, "paletteOpen")}
    rows = steps["open"]["rows"]
    assert rows == PALETTE_ROW_LIMIT and steps["open"]["selected"] == 0, steps["open"]
    # 最初の行は最初の配色（名前の無い `colorscheme` ではない）なので、開いた時点でプレビューされる
    # （ADR 0150 決定 4）。
    first = steps["open"]["ground"]
    assert first != saved, f"the first scheme is not previewed on opening: {steps['open']}"
    press(window, VK_UP)
    steps["wrapped"] = palette_look(window, frames, "paletteWrapped")
    assert steps["wrapped"]["selected"] == rows - 1, f"Up on the first row: {steps['wrapped']}"
    # 最後の行は名前の無い `colorscheme` なので、保存した配色に戻る。
    assert steps["wrapped"]["ground"] == saved, \
        f"the bare command on the last row changed the body ground: {steps['wrapped']}"
    press(window, VK_UP, 3)
    steps["upThree"] = palette_look(window, frames, "paletteUpThree")
    assert steps["upThree"]["selected"] == rows - 4, f"three more Ups: {steps['upThree']}"
    assert steps["upThree"]["ground"] not in (saved, first), \
        f"the focused scheme is not previewed on the body: {steps['upThree']}"
    press(window, VK_ESCAPE)
    steps["cancelled"] = palette_look(window, frames, "paletteCancelled")
    assert steps["cancelled"]["ground"] == saved, \
        f"Esc did not return to the scheme before the input: {steps['cancelled']}"
    open_schemes(window)
    time.sleep(PALETTE_SETTLE_SECONDS)
    if not press_chord(window, VK_CONTROL, VK_P):
        raise ForegroundRefused("the window could not take the foreground")
    steps["controlP"] = palette_look(window, frames, "paletteControlP")
    assert steps["controlP"]["selected"] == rows - 1, f"Ctrl+P in the palette: {steps['controlP']}"
    press(window, VK_ESCAPE)
    steps["closed"] = palette_look(window, frames, "paletteClosed")
    assert steps["closed"]["ground"] == saved, \
        f"Esc did not return to the scheme before the input: {steps['closed']}"
    # Enter で確定すると面が閉じ、選んだ配色（開いた時点でプレビューされた最初の配色）が残る。
    open_schemes(window)
    press(window, VK_RETURN)
    closed = await_palette_closed(window)
    steps["confirmed"] = palette_look(window, frames, "paletteConfirmed")
    assert closed, f"Enter did not close the palette: {steps['confirmed']}"
    assert steps["confirmed"]["ground"] == first, \
        f"Enter did not keep the chosen scheme: {steps['confirmed']} (chosen {first})"
    return steps


def verify_palette(executable: Path, environment: dict, appearance: str,
                   frames: Path | None) -> dict:
    """Issue #706: the palette keys, the scroll window and the colorscheme preview (ADR 0150)."""
    process, window, _ = start(executable, environment)
    try:
        raise_window(window)
        enlarge_for_palette(window)
        time.sleep(0.6)
        try:
            result = {"driven": True, "steps": drive_palette(window, appearance, frames)}
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the palette keys stay in the unit tests"}
        close(window)
        result["exitCode"] = process.wait(timeout=5)
        assert result["exitCode"] == 0, result["exitCode"]
    finally:
        stop(process)
    return result


# Markdown のプレビュー（Issue #801・ADR 0155）。配色は Ctrl+P の `:colorscheme` で選び、格子は
# 1 行 20,000 文字の文書（巨大な行のしきい値 16,384 より長い）を「はい」で開く。
VK_M = 0x4D
PREVIEW_SCHEMES = {"dark": "ubuntu-aubergine", "light": "neutral-light"}
PREVIEW_GRID_LENGTH = 20_000
# 文書の差し替えを待つ上限（Issue #813: 固定の sleep ではなく描かれた絵の値で待つ）。
PREVIEW_DOCUMENT_SECONDS = 3.0


def palette_command(window, command: str) -> None:
    """Run a settings command (`:...`) through Ctrl+P, in the ordinary mode."""
    if not press_chord(window, VK_CONTROL, VK_P):
        raise ForegroundRefused("the window could not take the foreground")
    time.sleep(PALETTE_SETTLE_SECONDS)
    write_text(window, command)
    time.sleep(PALETTE_SETTLE_SECONDS)
    press(window, VK_RETURN)
    time.sleep(TAB_SETTLE_SECONDS)


def preview_scheme(window, scheme: str) -> None:
    palette_command(window, f":colorscheme {PREVIEW_SCHEMES[scheme]}")


# タスクリストのチェックボックス（Issue #1101・ADR 0155 の追補 23）の一辺の画素の範囲。
PREVIEW_TASK_SIDE = (8, 64)


def outlined(pixels: bytes, width: int, corner: tuple, side: int, colour: list) -> bool:
    """Whether the square at corner (left, top) of side is the outline of a task check box: its
    four edges are in one colour, the pixels just outside its top-left corner are not, and the
    inside between the edges holds no pixel of that colour (not a filled panel nor
    the strokes of a glyph)."""
    left, top = corner
    right, bottom = left + side - 1, top + side - 1
    edges = ([(x, bottom) for x in range(left, right + 1)]
             + [(x, y) for y in range(top, bottom + 1) for x in (left, right)])
    middle = (top + bottom) // 2
    # 枠の線の太さ（1 DIP を切り捨てた画素・150% までの DPI で 1）。
    thick = 1
    while thick < 3 and pixel(pixels, width, left + thick, middle) == colour:
        thick += 1
    outside = [(left - 1, top), (left, top - 1), (left - 1, middle), (right + 1, middle)]
    return (all(pixel(pixels, width, x, y) == colour for x, y in edges)
            and all(pixel(pixels, width, x, y) != colour for x, y in outside)
            and all(pixel(pixels, width, x, y) != colour
                    for y in range(top + thick, bottom - thick + 1)
                    for x in range(left + thick, right - thick + 1)))


def outline_squares(pixels: bytes, width: int, band: tuple) -> list:
    """The task check boxes in band, top to bottom, as (left, top, side): a run of one colour across
    a row whose length is a check box side and which closes into a square outline."""
    left, top, right, bottom = band
    found = []
    for y in range(top, bottom):
        row = [pixel(pixels, width, x, y) for x in range(left, right)]
        start = 0
        while start < len(row):
            end = start
            while end + 1 < len(row) and row[end + 1] == row[start]:
                end += 1
            side = end - start + 1
            if (PREVIEW_TASK_SIDE[0] <= side <= PREVIEW_TASK_SIDE[1] and y + side <= bottom
                    and outlined(pixels, width, (left + start, y), side, row[start])):
                found.append((left + start, y, side))
            start = end + 1
    return found


def toggle_preview_task(window, before: bytes, size: tuple, band: tuple) -> dict:
    """Issue #1101: one click on the first check box of the preview edits the body once, and the
    preview redrawn after the tick shows the box toggled (its inside changes)."""
    width, _ = size
    boxes = outline_squares(before, width, band)
    record: dict = {"taskBoxes": len(boxes)}
    assert boxes, "the preview shows no task check box"
    left, top, side = boxes[0]
    inside = (left + 2, top + 2, left + side - 2, top + side - 2)
    record["taskBox"] = [left, top, side]
    click(window, left + side // 2, top + side // 2)
    deadline = time.monotonic() + PREVIEW_DOCUMENT_SECONDS
    after = before
    while time.monotonic() < deadline and not box_changed(before, after, width, inside):
        time.sleep(0.1)
        after = capture(window, *size)
    record["taskToggled"] = box_changed(before, after, width, inside)
    assert record["taskToggled"], "a click on the check box did not toggle the task"
    return record


def band_inked(pixels: bytes, width: int, band: tuple) -> bool:
    """Whether band holds more than its ground (the colour of its top-left pixel): text is drawn."""
    left, top, right, bottom = band
    ground = pixels[(top * width + left) * 4:(top * width + left + 1) * 4] * (right - left)
    return any(pixels[(y * width + left) * 4:(y * width + right) * 4] != ground
               for y in range(top, bottom))


def await_preview_document(window, before: bytes, size: tuple,
                           band: tuple) -> tuple[bytes, float | None]:
    """Capture until the preview band differs from before, holds text, and repeats in the next
    capture: the frame after the preview's document was replaced (documentReplaced, Issue #813).

    The seconds it took, or None at PREVIEW_DOCUMENT_SECONDS. A quiet preview tick does not draw
    (ADR 0155), so the band repeats once the parse result is painted."""
    width, height = size
    began = time.monotonic()
    previous = before
    while True:
        time.sleep(0.05)
        pixels = capture(window, width, height)
        if (box_changed(before, pixels, width, band) and band_inked(pixels, width, band)
                and not box_changed(previous, pixels, width, band)):
            return pixels, round(time.monotonic() - began, 2)
        if time.monotonic() - began > PREVIEW_DOCUMENT_SECONDS:
            return pixels, None
        previous = pixels


def drive_preview(window, scheme: str, frames: Path | None) -> dict:
    """The steps of verify_preview on one window, in the ordinary mode."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    size = (width, height)
    record: dict = {"dpi": dpi, "scheme": scheme}
    if scheme in PREVIEW_SCHEMES:
        preview_scheme(window, scheme)
    start_frame = capture(window, width, height)
    bands, divider = pane_bands(width, height, dpi, "vertical")
    tab_chord(window, [VK_CONTROL, VK_SHIFT], VK_M)
    opened, seconds = await_preview_document(window, start_frame, size, bands[1])
    record["documentShownSeconds"] = seconds
    assert seconds is not None, "the preview never drew its document"
    snapshot(frames, window, f"previewOpened-{scheme}" if scheme in PREVIEW_SCHEMES else "previewGrid")
    record["openedDivider"] = divider_colours(opened, width, divider)
    record["openedRightChanged"] = box_changed(start_frame, opened, width, bands[1])
    assert record["openedRightChanged"], "Ctrl+Shift+M left the right band unchanged"
    if scheme not in PREVIEW_SCHEMES:
        return record
    write_text(window, "hello")
    typed, seconds = await_preview_document(window, opened, size, bands[1])
    record["documentReplacedSeconds"] = seconds
    assert seconds is not None, "typing never changed the preview"
    snapshot(frames, window, f"previewUpdated-{scheme}")
    left = body_points(width, height, dpi, split="vertical", pane=0)
    record["caretBeforeClick"] = accent_count(typed, width, pane_body_box(left, 3))
    click(window, (bands[1][0] + bands[1][2]) // 2, (bands[1][1] + bands[1][3]) // 2)
    clicked = await_new_frame(window, typed, size, seconds=1.0)
    record["clickKeptLeftPane"] = (
        accent_count(clicked, width, pane_body_box(left, 3)) == record["caretBeforeClick"]
        and not box_changed(typed, clicked, width, bands[0]))
    assert record["clickKeptLeftPane"], "a click in the preview moved the caret or the pane"
    record.update(toggle_preview_task(window, clicked, size, bands[1]))
    snapshot(frames, window, f"previewTask-{scheme}")
    clicked = capture(window, width, height)
    # Issue #1354（D77）: Ctrl+Shift+M は側の枠 → 全面 → 閉じる と巡る。2 回目で全面（左の本文の帯も
    # プレビューに変わる）、3 回目で閉じる。
    full = split_chord(window, clicked, size, frames, f"previewCycledFull-{scheme}",
                       ([VK_CONTROL, VK_SHIFT], VK_M))
    record["fullChangedLeft"] = box_changed(clicked, full, width, bands[0])
    assert record["fullChangedLeft"], "the second Ctrl+Shift+M did not move the preview to full"
    closed = split_chord(window, full, size, frames, f"previewClosed-{scheme}",
                         ([VK_CONTROL, VK_SHIFT], VK_M))
    record["closedDivider"] = divider_colours(closed, width, divider)
    record["closedChanged"] = box_changed(clicked, closed, width, bands[1])
    assert record["closedChanged"], "the third Ctrl+Shift+M did not close the preview"
    return record


def verify_preview(executable: Path, environment: dict, scheme: str, output: Path,
                   frames: Path | None) -> dict:
    """Issue #801: Ctrl+Shift+M, the preview pane drawn, updated after typing, and closed."""
    root = Path(__file__).resolve().parents[1]
    if scheme in PREVIEW_SCHEMES:
        opened = root / "tests/preview/sample.md"
    else:
        opened = output / "preview-grid.md"
        opened.write_text(("word " * (PREVIEW_GRID_LENGTH // 5)).rstrip() + "\n", encoding="utf-8")
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        if scheme not in PREVIEW_SCHEMES:
            assert answer_question(process, True), "the grid question did not come up"
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        try:
            record = {"driven": True, **drive_preview(window, scheme, frames)}
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the preview stays in the unit tests"}
        close(window)
        record["closeConfirmationDismissed"] = dismiss_dialog(process, IDNO)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


def drive_preview_full(window, frames: Path | None) -> dict:
    """The steps of verify_preview_full on one window, in the ordinary mode (Issue #1145)."""
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    dpi = user.GetDpiForWindow(window)
    size = (width, height)
    bands, _ = pane_bands(width, height, dpi)
    band = bands[0]
    status = (0, band[3], width, height)
    record: dict = {"dpi": dpi}
    start_frame = capture(window, width, height)
    palette_command(window, ":preview full")
    full, seconds = await_preview_document(window, start_frame, size, band)
    record["documentShownSeconds"] = seconds
    assert seconds is not None, "the full preview never drew its document"
    snapshot(frames, window, "previewFull")
    body = body_points(width, height, dpi)
    gutter = (body["bandLeft"], body["bandTop"], body["gutter"], band[3])
    # 全面では gutter の地を塗らず、本文の面の全部がプレビューの地（ADR 0155 の改訂 15）。
    record["gutterRepainted"] = box_changed(start_frame, full, width, gutter)
    assert record["gutterRepainted"], "the gutter is still drawn under the full preview"
    write_text(window, "x")
    refused = await_new_frame(window, full, size, seconds=2.0)
    record["refusalShown"] = box_changed(full, refused, width, status)
    record["bodyKept"] = not box_changed(full, refused, width, band)
    assert record["refusalShown"] and record["bodyKept"], "typing in the full preview reached the body"
    snapshot(frames, window, "previewFullRefused")
    # Ctrl+A は全部の要素を選び、選択の面を文字の下に塗る（ADR 0155 の改訂 18・#1052）。
    # Ctrl+C は実機のクリップボードを書き換えるので、ここでは押さない（契約は替え玉で守る）。
    assert press_chord(window, VK_CONTROL, ord("A")), "Ctrl+A was not delivered"
    selected = await_new_frame(window, refused, size, seconds=2.0)
    record["selectionShown"] = box_changed(refused, selected, width, band)
    assert record["selectionShown"], "Ctrl+A did not paint the selection in the full preview"
    snapshot(frames, window, "previewFullSelected")
    refused = selected
    press(window, VK_ESCAPE)
    back = await_new_frame(window, refused, size, seconds=2.0)
    snapshot(frames, window, "previewFullLeft")
    record["bodyRestored"] = not box_changed(start_frame, back, width, band)
    assert record["bodyRestored"], "Esc did not bring the body back as it was"
    return record


def verify_preview_full(executable: Path, environment: dict, frames: Path | None) -> dict:
    """Issue #1145: `:preview full` draws the preview over the whole body (no gutter), typed keys
    are refused with one line in the status bar and leave the body as it was, and Esc brings the
    body back (ADR 0155 の改訂 15〜17)."""
    root = Path(__file__).resolve().parents[1]
    process, window, _ = start(executable, environment, [str(root / "tests/preview/sample.md")])
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        try:
            record = {"driven": True, **drive_preview_full(window, frames)}
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the full preview stays in the unit tests"}
        close(window)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


SYNTAX_INK_PIXELS = 12
SYNTAX_WINDOW_DIPS = (960, 860)


def syntax_inks(pixels: bytes, width: int, body: dict, rows: int) -> list:
    """The exact colours that fill at least SYNTAX_INK_PIXELS pixels of the body text, apart from
    each row's ground. Glyph stems are drawn in the pure ink, so one colour per syntax role shows."""
    counts: dict = {}
    for index in range(rows):
        top = body["firstRowTop"] + body["lineHeight"] * index
        ground = row_ground(pixels, width, body, index)
        for y in range(top, top + body["lineHeight"]):
            for x in range(body["contentLeft"], width - 4):
                value = tuple(pixel(pixels, width, x, y))
                if list(value) != ground:
                    counts[value] = counts.get(value, 0) + 1
    return sorted(([list(colour), count] for colour, count in counts.items()
                   if count >= SYNTAX_INK_PIXELS), key=lambda item: -item[1])


def verify_syntax(executable: Path, environment: dict, scheme: str, frames: Path | None) -> dict:
    """Issue #816: tests/syntax/sample.cpp drawn in the C++ colours of the scheme (ADR 0156).

    The scheme is chosen with Ctrl+P and :colorscheme, so it takes the foreground once. Issue #839:
    in the same run, `:set display=grid` (Ctrl+P again, still in the foreground) draws the sample as
    the grid, which shows the same ink colours (syntax-grid-<scheme>.png)."""
    root = Path(__file__).resolve().parents[1]
    opened = root / "tests/syntax/sample.cpp"
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        try:
            preview_scheme(window, scheme)
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the colours stay in the unit tests"}
        dpi = user.GetDpiForWindow(window)
        # 見本の 30 行が入る大きさにする（posted ではない SetWindowPos・前面は取らない）。
        assert user.SetWindowPos(window, None, 0, 0, to_pixels(SYNTAX_WINDOW_DIPS[0], dpi),
                                 to_pixels(SYNTAX_WINDOW_DIPS[1], dpi), SWP_NOMOVE_NOZORDER)
        time.sleep(TAB_SETTLE_SECONDS)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        pixels = capture(window, width, height)
        snapshot(frames, window, f"syntax-{scheme}")
        body = body_points(width, height, dpi)
        rows = min(body["visibleLines"], 30)
        inks = syntax_inks(pixels, width, body, rows)
        record = {"driven": True, "dpi": dpi, "scheme": scheme, "rows": rows,
                  "inkColours": len(inks), "inks": inks[:12]}
        # 本文の色（text）と、コメント・キーワード・型・文字列・数字の少なくとも 4 色が字の芯に出る。
        assert len(inks) >= 5, f"the C++ sample shows too few ink colours {inks[:12]}"
        # #839: 格子の画面行も同じ字句器の区間で塗る（行の高さと上端は text と同じ）。
        palette_command(window, ":set display=grid")
        gridded = capture(window, width, height)
        snapshot(frames, window, f"syntax-grid-{scheme}")
        grid_inks = syntax_inks(gridded, width, body, rows)
        record.update({"gridChanged": gridded != pixels, "gridInkColours": len(grid_inks),
                       "gridInks": grid_inks[:12]})
        assert gridded != pixels, "`:set display=grid` left the body as it was"
        assert len(grid_inks) >= 5, f"the grid sample shows too few ink colours {grid_inks[:12]}"
        close(window)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


GUTTER_POLLS = 30
GUTTER_PADDING_DIPS = 16
GUTTER_POLL_SECONDS = 0.1


def gutter_ink_left(pixels: bytes, width: int, body: dict, index: int) -> int | None:
    """The leftmost x in the gutter of row `index` whose colour is not the gutter ground."""
    top = body["firstRowTop"] + body["lineHeight"] * index
    ground = pixel(pixels, width, body["bandLeft"] + 1, top + 1)
    for x in range(body["bandLeft"] + 1, body["gutter"]):
        for y in range(top, top + body["lineHeight"]):
            if pixel(pixels, width, x, y) != ground:
                return x
    return None


def verify_gutter(executable: Path, environment: dict, frames: Path | None) -> dict:
    """Issue #1041: `:set relativenumber` redraws only the gutter (ADR 0008 addendum).

    The caret stays on line 1 of tests/syntax/sample.cpp. Line 1 turns into its absolute number on
    the left and the other rows into distances, so the gutter changes and the body does not; the
    ink of row 0 starts further left. Ctrl+P takes the foreground once (`:set rnu`)."""
    root = Path(__file__).resolve().parents[1]
    opened = root / "tests/syntax/sample.cpp"
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        dpi = user.GetDpiForWindow(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        body = body_points(width, height, dpi)
        before = capture(window, width, height)
        snapshot(frames, window, "gutter-before")
        try:
            palette_command(window, ":set rnu")
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the gutter stays in nib_window_tests"}
        # 面が閉じて行番号が描き直されるまで待つ（Enter の後の 1 frame は面が残る・#1098 の 1 回目）。
        after = capture(window, width, height)
        for _ in range(GUTTER_POLLS):
            if gutter_ink_left(after, width, body, 0) != gutter_ink_left(before, width, body, 0):
                break
            time.sleep(GUTTER_POLL_SECONDS)
            after = capture(window, width, height)
        time.sleep(GUTTER_POLL_SECONDS)
        after = capture(window, width, height)
        snapshot(frames, window, "gutter-relativenumber")
        rows = min(body["visibleLines"], 8)
        bottom = body["firstRowTop"] + body["lineHeight"] * rows

        def strip(pixels: bytes, left: int, right: int) -> list:
            return [pixel(pixels, width, x, y) for y in range(body["firstRowTop"], bottom)
                    for x in range(left, right)]

        gutter_changed = strip(before, body["bandLeft"], body["gutter"]) != strip(
            after, body["bandLeft"], body["gutter"])
        # キャレットの升（行頭の 1 升ぶん）は点滅するので比べない。
        text_left = body["contentLeft"] + body["lineHeight"]
        body_kept = strip(before, text_left, width - 4) == strip(after, text_left, width - 4)
        left_before = gutter_ink_left(before, width, body, 0)
        left_after = gutter_ink_left(after, width, body, 0)
        changed = [(x, y) for y in range(body["firstRowTop"], bottom)
                   for x in range(text_left, width - 4)
                   if pixel(before, width, x, y) != pixel(after, width, x, y)]
        box = ([min(p[0] for p in changed), min(p[1] for p in changed),
                max(p[0] for p in changed), max(p[1] for p in changed)] if changed else None)
        record = {"driven": True, "dpi": dpi, "rows": rows, "gutterChanged": gutter_changed,
                  "bodyKept": body_kept, "row0InkLeft": [left_before, left_after],
                  "body": body, "bodyChangedPixels": len(changed), "bodyChangedBox": box}
        print(json.dumps(record, ensure_ascii=False), file=sys.stderr)
        assert gutter_changed, "`:set rnu` left the gutter as it was"
        assert body_kept, "`:set rnu` changed the body text"
        # 左寄せの番号は右の余白と同じ幅（renderer の gutter_padding_dips = 16）を左にも置く。
        padding = to_pixels(int(GUTTER_PADDING_DIPS + 0.5), dpi)
        record["gutterPadding"] = padding
        moved = (left_before is not None and left_after is not None
                 and padding <= left_after < left_before)
        assert moved, "the caret line number did not move left to the padding"
        close(window)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


EXPLORER_PANEL_DIPS = 240
CRLF = bytes([13, 10])
EXPLORER_SETTLE_SECONDS = 0.8
VK_E = 0x45
VK_J = 0x4A
VK_L = 0x4C


def explorer_probe(width: int, height: int, dpi: int) -> tuple[int, int]:
    """A point inside the explorer panel near its bottom, where no row is drawn in this run: the
    panel is min(240 DIP, 40 % of the client) wide over the body band (core::explorer_layout)."""
    panel = min(to_pixels(EXPLORER_PANEL_DIPS, dpi), width * 40 // 100)
    _, _, _, bottom = pane_bands(width, height, dpi)[0][0]
    return panel // 2, bottom - 4


def write_explorer_root(output: Path) -> Path:
    root = output / "explorer-root"
    (root / "sub").mkdir(parents=True, exist_ok=True)
    (root / "sub" / "inner.txt").write_bytes(b"inner" + CRLF)
    (root / "top.txt").write_bytes(b"top" + CRLF)
    return root


def explorer_ground(window, frames: Path | None, name: str) -> list[int]:
    time.sleep(EXPLORER_SETTLE_SECONDS)
    snapshot(frames, window, name)
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    x, y = explorer_probe(width, height, user.GetDpiForWindow(window))
    return pixel(capture(window, width, height), width, x, y)


def drive_explorer(window, root: Path, frames: Path | None) -> dict:
    """The Vim toggle and `:set root=` (posted) give the panel a root; Ctrl+Shift+E shows the panel
    with the focus; the keys j l j Enter open sub/inner.txt as a new tab; Ctrl+Shift+E takes the
    focus only, Esc gives it back, and Ctrl+Shift+E twice (focus, then hide) takes the panel away.
    The root goes through Vim's Ex line because the Ctrl+P settings list takes listed commands."""
    client = rectangle(window, user.GetClientRect)
    dpi = user.GetDpiForWindow(window)
    toggle = toggle_points(client[2] - client[0], client[3] - client[1], dpi)
    click(window, toggle["vim"][0], toggle["vim"][1])
    time.sleep(0.5)
    send_key_sequence(window, f":set root={root}<CR>")
    record = {"before": explorer_ground(window, frames, "explorer-before")}
    chord = [VK_CONTROL, VK_SHIFT]
    if not press_combination(window, chord, VK_E):
        raise ForegroundRefused("the window could not take the foreground")
    record["shown"] = explorer_ground(window, frames, "explorer-shown")
    assert record["shown"] != record["before"], "Ctrl+Shift+E did not show the panel"
    press(window, VK_J)
    time.sleep(EXPLORER_SETTLE_SECONDS)
    press(window, VK_L)
    explorer_ground(window, frames, "explorer-folder-open")
    press(window, VK_J)
    time.sleep(EXPLORER_SETTLE_SECONDS)
    press(window, VK_RETURN)
    record["fileOpened"] = explorer_ground(window, frames, "explorer-file-open")
    record["title"] = window_title(window)
    assert "inner.txt" in record["title"], f"Enter did not open inner.txt: {record['title']}"
    assert press_combination(window, chord, VK_E), "the focus chord was refused"
    record["focused"] = explorer_ground(window, frames, "explorer-focused")
    press(window, VK_ESCAPE)
    record["escaped"] = explorer_ground(window, frames, "explorer-escaped")
    assert press_combination(window, chord, VK_E), "the focus chord was refused"
    time.sleep(EXPLORER_SETTLE_SECONDS)
    assert press_combination(window, chord, VK_E), "the hide chord was refused"
    record["hidden"] = explorer_ground(window, frames, "explorer-hidden")
    assert record["hidden"] != record["shown"], "the second Ctrl+Shift+E did not hide the panel"
    assert record["hidden"] == record["before"], "the hidden panel left a mark on the body"
    return record


def verify_explorer(executable: Path, environment: dict, output: Path,
                    frames: Path | None) -> dict:
    """Issue #997: the explorer panel (ADR 0162 decision 9). It sends real keys (Ctrl+Shift+E and
    Ctrl+P take the foreground); j l Enter Esc are posted."""
    root = write_explorer_root(output)
    process, window, _ = start(executable, environment)
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        try:
            record = {"driven": True, **drive_explorer(window, root, frames)}
        except ForegroundRefused as refused:
            return {"driven": False, "note": f"{refused}; the panel stays in the unit tests"}
        close(window)
        dismiss_dialog(process, IDNO)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


VK_F = 0x46
VK_H = 0x48
VK_F3 = 0x72
FIND_DOCUMENT = "find sample\nbeta one\nbeta two\nbeta three\n"
# Ctrl+H は 4 行目の beta を 1 件、Ctrl+Enter は残りの 2 件を置き換える。
REPLACED_DOCUMENT = "find sample\nB one\nB two\nB three\n"


def replace_steps(window, closed: bytes, size: tuple, frames: Path | None) -> dict:
    """#1046 N1b: Ctrl+H → Enter → `B` Enter (one) → Ctrl+Enter (all) → Esc, one frame each."""
    assert press_chord(window, VK_CONTROL, VK_H), "Ctrl+H could not be sent"
    prompt = await_new_frame(window, closed, size)
    snapshot(frames, window, "replace-prompt")
    press(window, VK_RETURN)
    asked = await_new_frame(window, prompt, size)
    snapshot(frames, window, "replace-with")
    write_text(window, "B")
    typed = await_new_frame(window, asked, size)
    press(window, VK_RETURN)
    one = await_new_frame(window, typed, size)
    snapshot(frames, window, "replace-one")
    assert press_chord(window, VK_CONTROL, VK_RETURN), "Ctrl+Enter could not be sent"
    every = await_new_frame(window, one, size)
    snapshot(frames, window, "replace-all")
    press(window, VK_ESCAPE)
    escaped = await_new_frame(window, every, size)
    snapshot(frames, window, "replace-escape")
    return {"prompt": prompt, "with": typed, "one": one, "all": every, "escape": escaped}


def verify_find(executable: Path, environment: dict, output: Path, frames: Path | None) -> dict:
    """Issue #1127 (#1046 N1a): the ordinary find prompt, ADR 0174 decisions 3, 5 and 6.

    Ctrl+F opens 検索: on the left of the status bar, typing `beta` paints the matches below the
    caret (incsearch and the search face), Enter and F3 move the caret (the 行 X, 桁 Y item changes)
    with the prompt kept, and Esc closes the prompt while the matches stay painted. Ctrl+F takes the
    foreground once; the rest are posted keys."""
    opened = output / "find-sample.txt"
    opened.write_text(FIND_DOCUMENT, encoding="utf-8", newline="\n")
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        dpi = user.GetDpiForWindow(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        size = (width, height)
        body = body_points(width, height, dpi)
        left = status_left_box(width, height, dpi)
        position = status_item_box(width, height, dpi, 0)
        # F3 の後のキャレットは 3 行目（index 2）なので、キャレットの無い 4 行目で塗りを比べる。
        row = content_row_box(body, 3, width, dpi)
        before = capture(window, width, height)
        snapshot(frames, window, "find-before")
        if not press_chord(window, VK_CONTROL, VK_F):
            return {"driven": False, "note": "the window could not take the foreground; the "
                    "prompt stays in the --find-replace unit tests"}
        prompted = await_new_frame(window, before, size)
        snapshot(frames, window, "find-prompt")
        write_text(window, "beta")
        typed = await_new_frame(window, prompted, size)
        snapshot(frames, window, "find-typed")
        press(window, VK_RETURN)
        entered = await_new_frame(window, typed, size)
        snapshot(frames, window, "find-enter")
        press(window, VK_F3)
        hopped = await_new_frame(window, entered, size)
        snapshot(frames, window, "find-f3")
        press(window, VK_ESCAPE)
        closed = await_new_frame(window, hopped, size)
        snapshot(frames, window, "find-escape")
        replaced = replace_steps(window, closed, size, frames)
        # 置換で本文が変わったので、閉じる前に保存する（「保存しますか」を出さない）。
        saved = try_saving(window, opened)

        def box(pixels: bytes, area: tuple) -> list:
            return box_pixels(pixels, width, area)

        record = {
            "driven": True, "dpi": dpi,
            "promptShown": box(prompted, left) != box(before, left),
            "matchesPainted": box(typed, row) != box(before, row),
            "enterMoved": box(entered, position) != box(typed, position),
            "enterKeptPrompt": box(entered, left) != box(before, left),
            "f3Moved": box(hopped, position) != box(entered, position),
            "escapeClosedPrompt": box(closed, left) == box(before, left),
            "matchesStayed": box(closed, row) != box(before, row),
        }
        rows = [content_row_box(body, index, width, dpi) for index in range(1, 4)]

        def changed(first: bytes, second: bytes) -> bool:
            return any(box(first, area) != box(second, area) for area in rows)

        record.update({
            "replacePromptShown": box(replaced["prompt"], left) != box(closed, left),
            "replaceWithShown": box(replaced["with"], left) != box(replaced["prompt"], left),
            "replacedOne": changed(replaced["one"], replaced["with"]),
            "replacedAll": changed(replaced["all"], replaced["one"]),
            "replaceEscapeClosed": box(replaced["escape"], left) == box(before, left),
            "replacedBytes": opened.read_text(encoding="utf-8") == REPLACED_DOCUMENT,
            "saved": saved.get("driven", False),
        })
        print(json.dumps(record, ensure_ascii=False), file=sys.stderr)
        for name in ("promptShown", "matchesPainted", "enterMoved", "enterKeptPrompt", "f3Moved",
                     "escapeClosedPrompt", "matchesStayed", "replacePromptShown",
                     "replaceWithShown", "replacedOne", "replacedAll", "replaceEscapeClosed",
                     "replacedBytes", "saved"):
            assert record[name], f"find: {name} did not hold"
        close(window)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


# イージーモーション（ADR 0163・#1782）の見本。1 行目に跳び先の語を 3 つ、2 行目に全角の語。
EASYMOTION_DOCUMENT = "alpha beta gamma\n日本語のテキスト\n"


def verify_easymotion(executable: Path, environment: dict, output: Path,
                      frames: Path | None) -> dict:
    """Issue #1782 (#998 stage M4, ADR 0163 decisions 6 and 8): the easymotion labels.

    The 通常 | Vim toggle is clicked (a posted click), then `\\\\w` paints the labels on the word
    starts after the caret (the first row changes, saved as <frames>/easymotion-labels.png with
    --capture), the label key `s` jumps to its target (the 行 X, 桁 Y item changes and the labels go
    away, <frames>/easymotion-jumped.png), and `\\\\f` then `テ` (a committed character, as WM_CHAR)
    jumps to the katakana word on the second row. Every key is a posted WM_CHAR, so the window
    never needs the foreground."""
    opened = output / "easymotion-sample.txt"
    opened.write_text(EASYMOTION_DOCUMENT, encoding="utf-8", newline="\n")
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        dpi = user.GetDpiForWindow(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        size = (width, height)
        body = body_points(width, height, dpi)
        position = status_item_box(width, height, dpi, 0)
        first = content_row_box(body, 0, width, dpi)
        toggle = toggle_points(width, height, dpi)
        click(window, toggle["vim"][0], toggle["vim"][1])
        time.sleep(0.5)
        before = capture(window, width, height)
        snapshot(frames, window, "easymotion-before")
        write_text(window, "\\\\w")
        labeled = await_new_frame(window, before, size)
        snapshot(frames, window, "easymotion-labels")
        write_text(window, "s")
        jumped = await_new_frame(window, labeled, size)
        snapshot(frames, window, "easymotion-jumped")
        write_text(window, "\\\\f")
        prompted = await_new_frame(window, jumped, size)
        snapshot(frames, window, "easymotion-character-line")
        write_text(window, "テ")
        landed = await_new_frame(window, prompted, size)
        snapshot(frames, window, "easymotion-character-jump")

        def box(pixels: bytes, area: tuple) -> list:
            return box_pixels(pixels, width, area)

        record = {
            "driven": True, "dpi": dpi,
            "labelsPainted": box(labeled, first) != box(before, first),
            "caretKeptWhileLabelled": box(labeled, position) == box(before, position),
            "labelJumped": box(jumped, position) != box(labeled, position),
            "characterLineShown": box(prompted, status_left_box(width, height, dpi))
            != box(jumped, status_left_box(width, height, dpi)),
            "characterJumped": box(landed, position) != box(prompted, position),
        }
        print(json.dumps(record, ensure_ascii=False), file=sys.stderr)
        for name in ("labelsPainted", "caretKeptWhileLabelled", "labelJumped",
                     "characterLineShown", "characterJumped"):
            assert record[name], f"easymotion: {name} did not hold"
        close(window)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


VK_DOWN = 0x28
# 起動画面の寸法（DIP）。core の start_screen_layout（src/core/StartScreenLayout.hpp の採用値）の写し。
START_COLUMN_DIPS = 480
START_COLUMN_MARGIN_DIPS = 16
START_TOP_DIPS = 36
START_TITLE_GAP_DIPS = 22
START_SECTION_GAP_DIPS = 16
START_HEADING_DIPS = 20
START_HEADING_GAP_DIPS = 4


def start_screen_boxes(body: dict, width: int, dpi: int) -> dict:
    """The column's title and first start row for a profile without history or bookmarks (the
    empty note sits above はじめる), mirroring core::start_screen_layout."""
    content = width - body["contentLeft"]
    column = min(to_pixels(START_COLUMN_DIPS, dpi),
                 content - 2 * to_pixels(START_COLUMN_MARGIN_DIPS, dpi))
    left = body["contentLeft"] + (content - column) // 2
    top = body["firstRowTop"] + to_pixels(START_TOP_DIPS, dpi)
    line = body["lineHeight"]
    title_bottom = top + (line * 3) // 2
    note = title_bottom + to_pixels(START_TITLE_GAP_DIPS, dpi)
    heading = note + line + to_pixels(START_SECTION_GAP_DIPS, dpi)
    row = heading + to_pixels(START_HEADING_DIPS, dpi) + to_pixels(START_HEADING_GAP_DIPS, dpi)
    return {"title": (left, top, left + column, title_bottom),
            "firstRow": (left, row, left + column, row + line)}


def verify_start_screen(executable: Path, environment: dict, frames: Path | None) -> dict:
    """Issue #1455 (#1018 stage 2, ADR 0172 decisions 4 and 5): the start screen of a start
    without arguments or a previous tab list.

    The fresh profile has no history and no bookmarks, so the screen shows the title, the empty note,
    はじめる and the keys. Down (posted) selects 新しいファイル (current_line across the row), a
    posted click on that row runs it (the selection goes away), Down and Esc select and clear again,
    and a typed character hides the whole screen. No key takes the foreground."""
    process, window, _ = start(executable, environment)
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        dpi = user.GetDpiForWindow(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        size = (width, height)
        boxes = start_screen_boxes(body_points(width, height, dpi), width, dpi)
        shown = capture(window, width, height)
        snapshot(frames, window, "start-screen")
        press(window, VK_DOWN)
        selected = await_new_frame(window, shown, size)
        snapshot(frames, window, "start-screen-selected")
        left, top, right, bottom = boxes["firstRow"]
        click(window, (left + right) // 2, (top + bottom) // 2)
        clicked = await_new_frame(window, selected, size)
        press(window, VK_DOWN)
        again = await_new_frame(window, clicked, size)
        press(window, VK_ESCAPE)
        cleared = await_new_frame(window, again, size)
        write_text(window, "a")
        typed = await_new_frame(window, cleared, size)
        snapshot(frames, window, "start-screen-typed")

        def box(pixels: bytes, area: tuple) -> list:
            return box_pixels(pixels, width, area)

        title = box(shown, boxes["title"])
        record = {
            "driven": True, "dpi": dpi,
            "titleDrawn": len({tuple(value) for value in title}) > 1,
            "downSelected": box(selected, boxes["firstRow"]) != box(shown, boxes["firstRow"]),
            "clickRan": box(clicked, boxes["firstRow"]) == box(shown, boxes["firstRow"]),
            "escapeCleared": box(cleared, boxes["firstRow"]) == box(shown, boxes["firstRow"]),
            "typingHid": box(typed, boxes["title"]) != title,
        }
        print(json.dumps(record, ensure_ascii=False), file=sys.stderr)
        for name in ("titleDrawn", "downSelected", "clickRan", "escapeCleared", "typingHid"):
            assert record[name], f"start screen: {name} did not hold"
        close(window)
        dismiss_dialog(process, IDNO)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


# Issue #1464: 窓の操作（＿ □ ×）は押した要素と離した要素が同じときだけ動かす（ADR 0056 の決定 9
# の追補）。送るのは窓の手続きが受ける非クライアントと client のメッセージだけ（前面を取らない）。
WM_NCLBUTTONDOWN = 0x00A1
WM_NCLBUTTONUP = 0x00A2
WM_CAPTURECHANGED = 0x0215
WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
HTMINBUTTON = 8
HTMAXBUTTON = 9
SW_RESTORE = 9
HTRIGHT = 11
HTTOP = 12
HTTOPLEFT = 13
HTTOPRIGHT = 14
CAPTION_SETTLE_SECONDS = 0.5
CAPTION_DOCUMENT = "caption\n"


def packed_point(x: int, y: int) -> int:
    """An lParam of two signed 16-bit words (a point left of or above the client is negative)."""
    return ((y & 0xFFFF) << 16) | (x & 0xFFFF)


def caption_buttons(window) -> dict:
    """Client points in the middle of ＿ □ ×, found by asking WM_NCHITTEST along the top rows."""
    dpi = user.GetDpiForWindow(window)
    client = rectangle(window, user.GetClientRect)
    width = client[2] - client[0]
    found = {}
    for code in (HTCLOSE, HTMAXBUTTON, HTMINBUTTON):
        hits = [(x, y) for y in range(2, to_pixels(30, dpi), 2) for x in range(width - 1, 0, -2)
                if ask_hit(window, x, y) == code]
        assert hits, f"no window button answered {code}"
        xs = [x for x, _ in hits]
        ys = [y for _, y in hits]
        found[code] = ((min(xs) + max(xs)) // 2, (min(ys) + max(ys)) // 2)
    return found


def post_nc(window, message: int, code: int, point: tuple) -> None:
    screen = w.POINT(point[0], point[1])
    assert user.ClientToScreen(window, c.byref(screen))
    assert user.PostMessageW(window, message, code, packed_point(screen.x, screen.y))


def post_client(window, message: int, point: tuple) -> None:
    assert user.PostMessageW(window, message, 1 if message == WM_LBUTTONDOWN else 0,
                             packed_point(point[0], point[1]))


def caption_state(window) -> str:
    # 閉じる道は先に窓を隠す（#1340）。隠れた窓は閉じたものとして読む。
    if not user.IsWindow(window) or not user.IsWindowVisible(window):
        return "closed"
    if user.IsIconic(window):
        return "minimized"
    if user.IsZoomed(window):
        return "maximized"
    return "normal"


def drive_caption_case(window, steps: list) -> str:
    """Post the steps, let the window take them, and read what the window became."""
    buttons = caption_buttons(window)
    client = rectangle(window, user.GetClientRect)
    body = ((client[2] - client[0]) // 2, (client[3] - client[1]) // 2)
    places = {"close": buttons[HTCLOSE], "max": buttons[HTMAXBUTTON],
              "min": buttons[HTMINBUTTON], "body": body, "outside": (-60, -60),
              "tab": tuple(active_tab_point(user.GetDpiForWindow(window)))}
    codes = {"close": HTCLOSE, "max": HTMAXBUTTON, "min": HTMINBUTTON}
    for message, place in steps:
        # 間違えて閉じた窓（直す前の振る舞い）には残りを送らない。
        if caption_state(window) == "closed":
            break
        if message == WM_CAPTURECHANGED:
            assert user.PostMessageW(window, WM_CAPTURECHANGED, 0, 0)
        elif message in (WM_NCLBUTTONDOWN, WM_NCLBUTTONUP):
            post_nc(window, message, codes[place], places[place])
        else:
            post_client(window, message, places[place])
        time.sleep(0.05)
    time.sleep(CAPTION_SETTLE_SECONDS)
    return caption_state(window)


# 名前・送る列・窓の答え。client の押し（本文・タブ）の後の × の WM_NCLBUTTONUP、違うボタン、外の
# 離し、捕まえの喪失は何もしない。同じボタンの押しと離し（捕まえの下では WM_LBUTTONUP）は動かす。
DOWN, UP, NC_DOWN, NC_UP, LOST = (WM_LBUTTONDOWN, WM_LBUTTONUP, WM_NCLBUTTONDOWN, WM_NCLBUTTONUP,
                                  WM_CAPTURECHANGED)
CAPTION_CASES = [
    ("body press, release over close", [(DOWN, "body"), (NC_UP, "close"), (UP, "body")], "normal"),
    ("tab press, release over close", [(DOWN, "tab"), (NC_UP, "close")], "normal"),
    ("release alone over close", [(NC_UP, "close")], "normal"),
    ("release alone over maximize", [(NC_UP, "max")], "normal"),
    ("release alone over minimize", [(NC_UP, "min")], "normal"),
    ("close press, release over maximize", [(NC_DOWN, "close"), (NC_UP, "max")], "normal"),
    ("close press, captured release over maximize", [(NC_DOWN, "close"), (UP, "max")], "normal"),
    ("maximize press, captured release over close", [(NC_DOWN, "max"), (UP, "close")], "normal"),
    ("minimize press, captured release over close", [(NC_DOWN, "min"), (UP, "close")], "normal"),
    ("close press, captured release on the body", [(NC_DOWN, "close"), (UP, "body")], "normal"),
    ("close press, captured release outside", [(NC_DOWN, "close"), (UP, "outside"),
                                               (NC_UP, "close")], "normal"),
    ("close press, capture lost", [(NC_DOWN, "close"), (LOST, "close"), (NC_UP, "close")],
     "normal"),
    ("maximize press and release", [(NC_DOWN, "max"), (UP, "max")], "maximized"),
    ("maximize press and release again", [(NC_DOWN, "max"), (UP, "max")], "normal"),
    ("minimize press and release", [(NC_DOWN, "min"), (UP, "min")], "minimized"),
    ("close press and release", [(NC_DOWN, "close"), (UP, "close")], "closed"),
]


def await_exit(process) -> int:
    """The exit code of a window that is closing (it may still be writing its lists)."""
    try:
        return process.wait(timeout=5)
    finally:
        stop(process)


def start_caption_window(executable: Path, environment: dict, arguments: list[str]):
    process, window, _ = start(executable, environment, arguments)
    time.sleep(0.6)
    assert await_cover_gone(window), "the WARP cover child is still over the window"
    return process, window


def verify_start_row_caption(executable: Path, environment: dict) -> dict:
    """A press on a start screen row (press_start_entry) released over close does not close it."""
    process, window = start_caption_window(executable, environment, [])
    try:
        dpi = user.GetDpiForWindow(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        left, top, right, bottom = start_screen_boxes(body_points(width, height, dpi), width,
                                                      dpi)["firstRow"]
        row = ((left + right) // 2, (top + bottom) // 2)
        post_client(window, WM_LBUTTONDOWN, row)
        time.sleep(0.05)
        post_nc(window, WM_NCLBUTTONUP, HTCLOSE, caption_buttons(window)[HTCLOSE])
        time.sleep(CAPTION_SETTLE_SECONDS)
        state = caption_state(window)
        if state != "closed":
            close(window)
            dismiss_dialog(process, IDNO, 1.0)
            process.wait(timeout=5)
    finally:
        stop(process)
    return {"name": "start screen row press, release over close", "state": state,
            "held": state == "normal"}


def verify_window_hit_cases(window) -> list:
    """Issue #1498: WM_NCHITTEST (sent, so the answer comes back) on the window procedure. A window
    that is not maximized answers its border before ＿ □ × (8 DIP, half of it over the buttons; the
    maximized corner is read after the maximize case)."""
    dpi = user.GetDpiForWindow(window)
    buttons = caption_buttons(window)
    client = rectangle(window, user.GetClientRect)
    right = client[2] - client[0] - 1
    close_x, close_y = buttons[HTCLOSE]
    thin = to_pixels(8, dpi) // 2
    cases = [
        ("top right corner", (right, 0), HTTOPRIGHT),
        ("top edge over close", (close_x, thin // 2), HTTOP),
        ("below the thin edge over close", (close_x, thin), HTCLOSE),
        ("top edge over maximize", (buttons[HTMAXBUTTON][0], 0), HTTOP),
        ("right edge over close", (right, close_y), HTRIGHT),
        ("inside close", buttons[HTCLOSE], HTCLOSE),
        ("inside maximize", buttons[HTMAXBUTTON], HTMAXBUTTON),
        ("inside minimize", buttons[HTMINBUTTON], HTMINBUTTON),
        ("top left corner", (0, 0), HTTOPLEFT),
    ]
    results = []
    for name, (x, y), wanted in cases:
        state = ask_hit(window, x, y)
        results.append({"name": f"hit: {name}", "state": state, "held": state == wanted})
    return results


def maximized_corner_case(window) -> dict:
    """The top right pixel of a maximized window is the close button (the window has no border).
    Read right after the maximize case, so no other call maximizes the window."""
    zoomed = rectangle(window, user.GetClientRect)
    corner = ask_hit(window, zoomed[2] - zoomed[0] - 1, 0) if user.IsZoomed(window) else 0
    return {"name": "hit: maximized top right corner", "state": corner, "held": corner == HTCLOSE}


def verify_caption(executable: Path, environment: dict, output: Path) -> dict:
    """Issue #1464: drive the window procedure with posted messages only (no foreground, no real
    pointer). A window that closed by mistake is started again, so every case is judged."""
    opened = output / "caption-sample.txt"
    opened.write_text(CAPTION_DOCUMENT, encoding="utf-8", newline="\n")
    results = []
    process, window = start_caption_window(executable, environment, [str(opened)])
    try:
        results.extend(verify_window_hit_cases(window))
        for name, steps, wanted in CAPTION_CASES:
            if caption_state(window) == "closed":
                await_exit(process)
                process, window = start_caption_window(executable, environment, [str(opened)])
            # 前の件の最小化と最大化は戻す（「もう一度 □」の件だけ最大化のまま始める）。
            keeps_zoom = name == "maximize press and release again"
            if user.IsIconic(window) or (user.IsZoomed(window) and not keeps_zoom):
                user.ShowWindow(window, SW_RESTORE)
                time.sleep(CAPTION_SETTLE_SECONDS)
            state = drive_caption_case(window, steps)
            results.append({"name": name, "state": state, "held": state == wanted})
            if name == "maximize press and release":
                results.append(maximized_corner_case(window))
        closed_code = await_exit(process) if caption_state(window) == "closed" else None
    finally:
        stop(process)
    results.append(verify_start_row_caption(executable, environment))
    failures = [result["name"] for result in results if not result["held"]]
    record = {"driven": True, "cases": results, "closeExitCode": closed_code,
              "failures": len(failures)}
    print(json.dumps(record, ensure_ascii=False), file=sys.stderr)
    assert not failures, f"caption: {failures}"
    assert closed_code == 0, f"caption: the close button exited with {closed_code}"
    return record

DOUBLE_CLICK_DOCUMENT = "wwwwwwwwwwwwwwwwwwww tail\nsecond\n"
DOUBLE_CLICKED_DOCUMENT = "X tail\nY"


def verify_double_click(executable: Path, environment: dict, output: Path,
                        frames: Path | None) -> dict:
    """Issue #1250: a double click on the body selects the word, a triple click the line.

    The first row starts with a long word so a point just right of the content edge lands inside it
    whatever the font. Posted presses (window_driver.double_click) need no real pointer; typed
    characters replace the selection, and Ctrl+S (the one foreground) writes the bytes that prove
    which ranges were selected: the word without the blank after it, the line with its newline."""
    opened = output / "double-click-sample.txt"
    opened.write_text(DOUBLE_CLICK_DOCUMENT, encoding="utf-8", newline="\n")
    process, window, _ = start(executable, environment, [str(opened)])
    try:
        raise_window(window)
        time.sleep(0.6)
        assert await_cover_gone(window), "the WARP cover child is still over the window"
        assert_uncovered(window)
        dpi = user.GetDpiForWindow(window)
        client = rectangle(window, user.GetClientRect)
        width, height = client[2] - client[0], client[3] - client[1]
        size = (width, height)
        body = body_points(width, height, dpi)
        x = body["contentLeft"] + to_pixels(6, dpi)
        before = capture(window, width, height)
        snapshot(frames, window, "double-click-before")
        double_click(window, x, row_middle(body, 0))
        selected = await_new_frame(window, before, size)
        snapshot(frames, window, "double-click-word")
        write_text(window, "X")
        typed = await_new_frame(window, selected, size)
        double_click(window, x, row_middle(body, 1), triple=True)
        lined = await_new_frame(window, typed, size)
        snapshot(frames, window, "double-click-line")
        write_text(window, "Y")
        await_new_frame(window, lined, size)
        snapshot(frames, window, "double-click-typed")
        saved = try_saving(window, opened)
        if not saved.get("driven", False):
            close(window)
            return {"driven": False, "note": saved["note"]}
        record = {"driven": True, "dpi": dpi,
                  "bytes": opened.read_text(encoding="utf-8"),
                  "selectionPainted": selected != before}
        print(json.dumps(record, ensure_ascii=False), file=sys.stderr)
        assert record["selectionPainted"], "double click: the selection was not painted"
        assert record["bytes"] == DOUBLE_CLICKED_DOCUMENT, f"double click: {record['bytes']!r}"
        close(window)
        record["exitCode"] = process.wait(timeout=5)
        assert record["exitCode"] == 0, record["exitCode"]
    finally:
        stop(process)
    return record


def main() -> None:
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, default=root / "build/NeNeNib.exe")
    parser.add_argument("--capture", type=Path, default=None,
                        help="save a PNG of the client area after each section into this directory")
    parser.add_argument("--keys", default=None,
                        help="with --capture: skip the sections, save before.png, send these keys "
                             "(fixture notation, e.g. ihello<Esc>), save after.png and frames.json; "
                             "exits 1 when the keys left the window unchanged")
    parser.add_argument("--open", type=Path, default=None,
                        help="open this file through the command line first; with --keys it is "
                             "the start of the keys, without --keys it is saved as opened.png")
    parser.add_argument("--vim", action="store_true",
                        help="with --keys: switch to Vim NORMAL before before.png")
    parser.add_argument("--tabs", action="store_true",
                        help="run the tab key section alone (Issue #239); it sends real keys")
    parser.add_argument("--split", action="store_true",
                        help="run the split section alone (Issue #683); it sends real keys")
    parser.add_argument("--preview", action="store_true",
                        help="run the Markdown preview section alone (Issue #801); it sends real keys")
    parser.add_argument("--preview-full", action="store_true",
                        help="run the full Markdown preview section alone (Issue #1145); it sends "
                             "real keys")
    parser.add_argument("--scheme", choices=["dark", "light", "grid"], default="dark",
                        help="with --preview: the colour scheme, or the grid document; "
                             "with --syntax: dark or light")
    parser.add_argument("--gutter", action="store_true",
                        help="Issue #1041: `:set rnu` redraws only the gutter (runs alone)")
    parser.add_argument("--syntax", action="store_true",
                        help="run the C++ colouring section alone (Issue #816); it sends real keys")
    parser.add_argument("--restore", action="store_true",
                        help="run the restore section alone (Issue #253); posted messages only")
    parser.add_argument("--grid", action="store_true",
                        help="run the grid section alone (Issue #546); posted messages only")
    parser.add_argument("--giant-text", action="store_true",
                        help="run the giant line text section alone (Issue #547); posted messages only")
    parser.add_argument("--autosave", action="store_true",
                        help="run the autosave section alone (Issue #515); posted messages only")
    parser.add_argument("--explorer", action="store_true",
                        help="run the explorer panel section alone (Issue #997); it sends real keys")
    parser.add_argument("--palette", action="store_true",
                        help="run the palette section alone (Issue #706); it sends real keys")
    parser.add_argument("--double-click", action="store_true",
                        help="run the body double/triple click section alone (Issue #1250); it "
                        "sends Ctrl+S")
    parser.add_argument("--caption", action="store_true",
                        help="run the window button press and release section alone (Issue #1464); "
                        "posted messages only")
    parser.add_argument("--find", action="store_true",
                        help="run the ordinary find section alone (Issue #1127); it sends Ctrl+F")
    parser.add_argument("--easymotion", action="store_true",
                        help="run the easymotion labels section alone (Issue #1782); posted "
                             "messages only")
    parser.add_argument("--start-screen", action="store_true",
                        help="run the start screen section alone (Issue #1455); posted messages only")
    arguments = parser.parse_args()
    if arguments.start_screen and (arguments.tabs or arguments.split or arguments.preview
                                   or arguments.restore or arguments.grid or arguments.giant_text
                                   or arguments.autosave or arguments.palette or arguments.syntax
                                   or arguments.gutter or arguments.explorer or arguments.find
                                   or arguments.double_click
                                   or arguments.keys is not None or arguments.open is not None):
        parser.error("--start-screen runs alone")
    if arguments.keys is not None and arguments.capture is None:
        parser.error("--keys needs --capture <dir>")
    if arguments.open is not None and arguments.capture is None:
        parser.error("--open needs --capture <dir>")
    if arguments.vim and arguments.keys is None:
        parser.error("--vim needs --keys")
    if arguments.tabs and (arguments.keys is not None or arguments.open is not None):
        parser.error("--tabs runs alone")
    if arguments.split and (arguments.tabs or arguments.keys is not None
                            or arguments.open is not None):
        parser.error("--split runs alone")
    if arguments.preview and (arguments.tabs or arguments.split or arguments.keys is not None
                              or arguments.open is not None):
        parser.error("--preview runs alone")
    if arguments.preview_full and (arguments.preview or arguments.tabs or arguments.split
                                   or arguments.keys is not None or arguments.open is not None):
        parser.error("--preview-full runs alone")
    if arguments.restore and (arguments.tabs or arguments.keys is not None
                              or arguments.open is not None):
        parser.error("--restore runs alone")
    if arguments.grid and (arguments.tabs or arguments.restore or arguments.keys is not None
                           or arguments.open is not None):
        parser.error("--grid runs alone")
    if arguments.giant_text and (arguments.grid or arguments.tabs or arguments.restore
                                 or arguments.keys is not None or arguments.open is not None):
        parser.error("--giant-text runs alone")
    if arguments.autosave and (arguments.tabs or arguments.restore or arguments.keys is not None
                               or arguments.open is not None):
        parser.error("--autosave runs alone")
    if arguments.palette and (arguments.tabs or arguments.restore or arguments.grid
                              or arguments.giant_text or arguments.autosave
                              or arguments.keys is not None or arguments.open is not None):
        parser.error("--palette runs alone")
    if arguments.syntax and (arguments.tabs or arguments.split or arguments.preview
                             or arguments.restore or arguments.grid or arguments.giant_text
                             or arguments.autosave or arguments.palette
                             or arguments.keys is not None or arguments.open is not None
                             or arguments.scheme == "grid"):
        parser.error("--syntax runs alone with --scheme dark or light")
    if arguments.explorer and (arguments.tabs or arguments.split or arguments.preview
                               or arguments.restore or arguments.grid or arguments.giant_text
                               or arguments.autosave or arguments.palette or arguments.syntax
                               or arguments.gutter
                               or arguments.keys is not None or arguments.open is not None):
        parser.error("--explorer runs alone")
    if arguments.gutter and (arguments.tabs or arguments.split or arguments.preview
                             or arguments.restore or arguments.grid or arguments.giant_text
                             or arguments.autosave or arguments.palette or arguments.syntax
                             or arguments.keys is not None or arguments.open is not None):
        parser.error("--gutter runs alone")
    if arguments.find and (arguments.tabs or arguments.split or arguments.preview
                           or arguments.restore or arguments.grid or arguments.giant_text
                           or arguments.autosave or arguments.palette or arguments.syntax
                           or arguments.gutter or arguments.explorer
                           or arguments.keys is not None or arguments.open is not None):
        parser.error("--find runs alone")
    if arguments.easymotion and (arguments.tabs or arguments.split or arguments.preview
                                 or arguments.restore or arguments.grid or arguments.giant_text
                                 or arguments.autosave or arguments.palette or arguments.syntax
                                 or arguments.gutter or arguments.explorer or arguments.find
                                 or arguments.keys is not None or arguments.open is not None):
        parser.error("--easymotion runs alone")
    if arguments.double_click and (arguments.tabs or arguments.split or arguments.preview
                                   or arguments.restore or arguments.grid or arguments.giant_text
                                   or arguments.autosave or arguments.palette or arguments.syntax
                                   or arguments.gutter or arguments.explorer or arguments.find
                                   or arguments.keys is not None or arguments.open is not None):
        parser.error("--double-click runs alone")
    frames = arguments.capture.resolve() if arguments.capture is not None else None
    if frames is not None:
        frames.mkdir(parents=True, exist_ok=True)
    output = root / "out/window-verification"
    output.mkdir(parents=True, exist_ok=True)
    executable = output / "NeNeNib.exe"
    shutil.copy2(arguments.executable, executable)
    isolated = Path(tempfile.mkdtemp(prefix="profile-", dir=output)).resolve()
    assert isolated.is_relative_to(output.resolve())
    environment = dict(os.environ, LOCALAPPDATA=str(isolated), APPDATA=str(isolated))
    become_dpi_aware()
    if arguments.tabs:
        try:
            record = verify_tabs(executable, environment, expected_appearance(), output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.split:
        try:
            record = verify_split(executable, environment, expected_appearance(), frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.preview_full:
        try:
            record = verify_preview_full(executable, environment, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.preview:
        try:
            record = verify_preview(executable, environment, arguments.scheme, output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.explorer:
        try:
            record = verify_explorer(executable, environment, output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.start_screen:
        try:
            record = verify_start_screen(executable, environment, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.caption:
        try:
            record = verify_caption(executable, environment, output)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.double_click:
        try:
            record = verify_double_click(executable, environment, output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.easymotion:
        try:
            record = verify_easymotion(executable, environment, output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.find:
        try:
            record = verify_find(executable, environment, output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.gutter:
        try:
            record = verify_gutter(executable, environment, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.syntax:
        try:
            record = verify_syntax(executable, environment, arguments.scheme, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.grid:
        try:
            record = verify_grid(executable, environment, expected_appearance(), output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.giant_text:
        try:
            record = verify_giant_text(executable, environment, expected_appearance(), output,
                                       frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.restore:
        try:
            record = verify_restore(executable, environment, expected_appearance(), output, frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.palette:
        try:
            record = verify_palette(executable, environment, expected_appearance(), frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.autosave:
        try:
            record = verify_autosave(executable, environment, expected_appearance(), frames)
        except WindowCovered as cover:
            print(cover)
            sys.exit(1)
        print(json.dumps(record, indent=2, ensure_ascii=False))
        return
    if arguments.keys is None and arguments.open is not None:
        record = capture_opened(executable, environment, frames, arguments.open.resolve())
        print(json.dumps(record, indent=2))
        if record["covered"]:
            print(f"another window covers the capture: {record['coveredBy']['class']} "
                  f"pid {record['coveredBy']['pid']}")
            sys.exit(1)
        return
    if arguments.keys is not None:
        opened = arguments.open.resolve() if arguments.open is not None else None
        record = drive_keys(executable, environment, frames, arguments.keys, opened,
                            arguments.vim)
        print(json.dumps(record, indent=2))
        if record["covered"]:
            print(f"another window covers the capture: {record['coveredBy']['class']} "
                  f"pid {record['coveredBy']['pid']}")
            sys.exit(1)
        if not record["changed"]:
            print("keys did not change the window within 8 s")
            sys.exit(1)
        return
    try:
        process, window, first_rect = start(executable, environment)
        try:
            appearance = expected_appearance()
            result = verify(window, appearance, output)
            snapshot(frames, window, "look")
            result["editing"] = verify_editing(window, process, appearance, output, frames)
            result["firstSeenWindowRect"] = first_rect
            result["shownAfterPlacement"] = first_rect[:2] != [0, 0]
            assert result["shownAfterPlacement"], f"the window was shown at {first_rect[:2]}"
            close(window)
            # この検査は本文を打ち替えたあとなので、閉じるときは未保存の確認が出る（ADR 0010 の決定 10）。
            result["closeConfirmationDismissed"] = dismiss_dialog(process, IDNO)
            assert result["closeConfirmationDismissed"], "WM_CLOSE did not ask about the unsaved body"
            result["closeExitCode"] = process.wait(timeout=5)
            assert result["closeExitCode"] == 0, result["closeExitCode"]
        finally:
            stop(process)
        result["documents"] = verify_documents(executable, environment, appearance, output, frames)
        # ADR 0014: IME の開閉は外から読め、変換そのものは本物の鍵が要るので別の 1 回の起動で測る。
        result["ime"] = verify_ime(executable, environment, appearance, output)
        # ADR 0013 の却下の条件は、窓が見えてから最初のフレームまでの面。別の 1 回の起動で記録する。
        result["firstPaint"] = verify_first_paint(executable, environment, appearance, output)
        # Issue #239: タブの鍵と閉じる順は、本物の鍵が要るので別の 2 回の起動で測る。
        result["tabs"] = verify_tabs(executable, environment, appearance, output, frames)
        # Issue #683: 枠の鍵は本物の鍵が要るので別の 1 回の起動で測る。
        result["split"] = verify_split(executable, environment, appearance, frames)
        # Issue #253: 前回のタブを戻す。一覧を残して起動し直すので、別の 4 回の起動で測る。
        result["restore"] = verify_restore(executable, environment, appearance, output, frames)
        # Issue #546: 1 行 16 MiB を格子で開く。問いに答えるので別の 1 回の起動で測る。
        result["grid"] = verify_grid(executable, environment, appearance, output, frames)
        # Issue #547: 同じ 1 行を text のまま開く。問いに「いいえ」で答える別の 1 回の起動で測る。
        result["giantText"] = verify_giant_text(executable, environment, appearance, output,
                                                frames)
        # Issue #515: 自動退避と起動の問い。殺して起動し直すので、別の 2 回の起動で測る。
        result["autosave"] = verify_autosave(executable, environment, appearance, frames)
        # Issue #706: 面の鍵・送り・配色のプレビュー。本物の鍵が要るので別の 1 回の起動で測る。
        result["palette"] = verify_palette(executable, environment, appearance, frames)
        (output / "look-slice-results.json").write_text(json.dumps(result, indent=2) + "\n",
                                                        encoding="utf-8")
        print(json.dumps(result, indent=2))
    except WindowCovered as cover:
        # 節の撮影も同じ確かめを通る（Issue #140）。覆われた画は判定にも PNG にも使わない。
        if frames is not None:
            (frames / "frames.json").write_text(
                json.dumps({"covered": True, "coveredBy": cover.report()}, indent=2) + "\n",
                encoding="utf-8")
        print(cover)
        sys.exit(1)


if __name__ == "__main__":
    main()
