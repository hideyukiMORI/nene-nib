"""Drive the NeNe Nib window from outside: start it, find it, post to it, close it (ADR 0011).

There is one driver for every script that needs a running editor, so eng/verify-window.py (which
reads pixels back) and eng/measure-speed.py (which reads the milestone file back) share the same
start / find / PostMessageW / dismiss / close path instead of growing a second one (ARC-001 /
ARC-012). The one pixel read-back (capture: the composed client area from the screen device
context, and its PNG form for eng/compare-frames.py, Issue #131) lives here too, so there is one
way to take a picture; nothing here judges a result, that belongs to the caller.

The real pointer is never moved and no real keyboard input is generated, with one exception:
press_chord uses SendInput, because posted messages cannot carry modifier state (GetKeyState only
follows keys that went through the raw input queue). Taking the foreground is refused often enough
on a busy desktop that it is retried a few times before the caller is told it failed.

Python standard library and ctypes only.
"""

from __future__ import annotations

import ctypes as c
from ctypes import wintypes as w
import os
from pathlib import Path
import shutil
import struct
import subprocess
import time
import zlib

user = c.WinDLL("user32", use_last_error=True)
kernel = c.WinDLL("kernel32", use_last_error=True)
gdi = c.WinDLL("gdi32", use_last_error=True)
dwm = c.WinDLL("dwmapi", use_last_error=True)


def api(dll, name, result, *arguments):
    function = getattr(dll, name)
    function.restype, function.argtypes = result, arguments
    return function


class KEYBDINPUT(c.Structure):
    _fields_ = [
        ("wVk", w.WORD), ("wScan", w.WORD), ("dwFlags", w.DWORD),
        ("dwTime", w.DWORD), ("dwExtraInfo", c.POINTER(w.ULONG)),
    ]


class INPUTPAYLOAD(c.Union):
    _fields_ = [("ki", KEYBDINPUT), ("padding", c.c_ubyte * 32)]


class INPUT(c.Structure):
    _fields_ = [("kind", w.DWORD), ("payload", INPUTPAYLOAD)]


class BITMAPINFOHEADER(c.Structure):
    _fields_ = [
        ("biSize", w.DWORD), ("biWidth", w.LONG), ("biHeight", w.LONG),
        ("biPlanes", w.WORD), ("biBitCount", w.WORD), ("biCompression", w.DWORD),
        ("biSizeImage", w.DWORD), ("biXPelsPerMeter", w.LONG), ("biYPelsPerMeter", w.LONG),
        ("biClrUsed", w.DWORD), ("biClrImportant", w.DWORD),
    ]


class BITMAPINFO(c.Structure):
    _fields_ = [("bmiHeader", BITMAPINFOHEADER), ("bmiColors", w.DWORD * 3)]


api(user, "SetProcessDpiAwarenessContext", w.BOOL, w.HANDLE)
api(user, "GetThreadDpiAwarenessContext", w.HANDLE)
api(user, "AreDpiAwarenessContextsEqual", w.BOOL, w.HANDLE, w.HANDLE)
api(user, "FindWindowExW", w.HWND, w.HWND, w.HWND, w.LPCWSTR, w.LPCWSTR)
api(user, "GetWindowThreadProcessId", w.DWORD, w.HWND, c.POINTER(w.DWORD))
api(user, "IsWindowVisible", w.BOOL, w.HWND)
api(user, "IsWindow", w.BOOL, w.HWND)
api(user, "GetWindowRect", w.BOOL, w.HWND, c.POINTER(w.RECT))
api(user, "GetClientRect", w.BOOL, w.HWND, c.POINTER(w.RECT))
# 窓の面が本当に見えているかを確かめる（別の窓が覆っていたら、測るのはその窓の面になる）。
api(user, "WindowFromPoint", w.HWND, w.POINT)
api(user, "GetAncestor", w.HWND, w.HWND, w.UINT)
api(user, "GetWindow", w.HWND, w.HWND, w.UINT)
api(user, "GetClassNameW", c.c_int, w.HWND, w.LPWSTR, c.c_int)
api(user, "GetWindowLongPtrW", c.c_ssize_t, w.HWND, c.c_int)
api(user, "GetDpiForWindow", w.UINT, w.HWND)
api(user, "GetDpiForSystem", w.UINT)
api(user, "ClientToScreen", w.BOOL, w.HWND, c.POINTER(w.POINT))
api(user, "SetWindowPos", w.BOOL, w.HWND, w.HWND, c.c_int, c.c_int, c.c_int, c.c_int, w.UINT)
api(user, "PostMessageW", w.BOOL, w.HWND, w.UINT, w.WPARAM, w.LPARAM)
api(user, "SendMessageW", w.LPARAM, w.HWND, w.UINT, w.WPARAM, w.LPARAM)
api(user, "GetWindowTextW", c.c_int, w.HWND, w.LPWSTR, c.c_int)
api(user, "SetForegroundWindow", w.BOOL, w.HWND)
api(user, "GetForegroundWindow", w.HWND)
api(user, "SendInput", w.UINT, w.UINT, c.c_void_p, c.c_int)
api(user, "AttachThreadInput", w.BOOL, w.DWORD, w.DWORD, w.BOOL)
api(user, "BringWindowToTop", w.BOOL, w.HWND)
api(user, "GetDC", w.HDC, w.HWND)
api(user, "ReleaseDC", c.c_int, w.HWND, w.HDC)
api(gdi, "CreateCompatibleDC", w.HDC, w.HDC)
api(gdi, "CreateCompatibleBitmap", w.HBITMAP, w.HDC, c.c_int, c.c_int)
api(gdi, "SelectObject", w.HGDIOBJ, w.HDC, w.HGDIOBJ)
api(gdi, "DeleteObject", w.BOOL, w.HGDIOBJ)
api(gdi, "DeleteDC", w.BOOL, w.HDC)
api(gdi, "BitBlt", w.BOOL, w.HDC, c.c_int, c.c_int, c.c_int, c.c_int, w.HDC, c.c_int, c.c_int, w.DWORD)
api(gdi, "GetDIBits", c.c_int, w.HDC, w.HBITMAP, w.UINT, w.UINT, w.LPVOID, c.POINTER(BITMAPINFO), w.UINT)
api(gdi, "GdiFlush", w.BOOL)
api(dwm, "DwmGetWindowAttribute", c.c_long, w.HWND, w.DWORD, w.LPVOID, w.DWORD)
api(kernel, "GetCurrentThreadId", w.DWORD)
api(kernel, "OpenThread", w.HANDLE, w.DWORD, w.BOOL, w.DWORD)
api(kernel, "SuspendThread", w.DWORD, w.HANDLE)
api(kernel, "ResumeThread", w.DWORD, w.HANDLE)
api(kernel, "CloseHandle", w.BOOL, w.HANDLE)

WINDOW_CLASS = "NeNeNib.Editor"
DIALOG_CLASS = "#32770"
WM_CLOSE = 0x0010
WM_COMMAND = 0x0111
# TaskDialog の TDM_CLICK_BUTTON（WM_USER + 102）。「保存しますか」は TaskDialog（ADR 0133 の追補 #1282）。
TDM_CLICK_BUTTON = 0x0400 + 102
IDYES = 6
IDNO = 7
IDCANCEL = 2
WM_NCHITTEST = 0x0084
WM_KEYDOWN = 0x0100
WM_CHAR = 0x0102
WM_TIMER = 0x0113
# 窓の自動退避のタイマーの番号（src/ui/win32/WindowTimer.hpp の WindowTimer::autosave・ADR 0137）。
AUTOSAVE_TIMER = 2
WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
WM_LBUTTONDBLCLK = 0x0203
VK_RETURN = 0x0D
VK_BACK = 0x08
VK_TAB = 0x09
VK_V = 0x56
VK_ESCAPE = 0x1B
VK_PRIOR = 0x21
VK_NEXT = 0x22
VK_CONTROL = 0x11
VK_SHIFT = 0x10
VK_F4 = 0x73
VK_T = 0x54
VK_W = 0x57
VK_S = 0x53
VK_SPACE = 0x20
VK_F = 0x46
# ローマ字で「にほんご」を打つ鍵（ADR 0014 の実機の節）。仮想キーは英字の大文字の符号。
VK_NIHONGO = [0x4E, 0x49, 0x48, 0x4F, 0x4E, 0x47, 0x4F]
INPUT_KEYBOARD = 1
KEYEVENTF_KEYUP = 0x0002
KEYEVENTF_UNICODE = 0x0004
SRCCOPY = 0x00CC0020
# PNG の署名（RFC 2083）。write_png / read_png が書いて読むのは 8-bit RGB・filter 0・非 interlace だけ。
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
PNG_RGB = 2
# 鍵の列の記法は tests/vim の fixture と同じ（<…> 以外の字は WM_CHAR）。読めない <…> は ValueError。
KEY_NAMES = {"<CR>": ("key", VK_RETURN), "<Esc>": ("key", VK_ESCAPE), "<BS>": ("key", VK_BACK),
             "<Tab>": ("key", VK_TAB), "<C-v>": ("chord", VK_V),
             # 通常 / Vim の切り替えの鍵（D61・Issue #771）。Ctrl と Shift を両方押す。
             "<C-S-Space>": ("shiftChord", VK_SPACE),
             # 同じ鍵を Ctrl+Shift を押したまま 2 回下ろす（2 回目は反復・bit 30）。切り替えは 1 回だけ。
             "<C-S-Space-held>": ("shiftChordHeld", VK_SPACE),
             # プロジェクトの全文検索の面を開く鍵（ADR 0167 の決定 1・#1003）。
             "<C-S-f>": ("shiftChord", VK_F)}
HTCAPTION = 2
HTCLOSE = 20
HWND_TOPMOST = c.c_void_p(-1)
SWP_NOMOVE_NOSIZE_SHOW = 0x0003 | 0x0040
GWL_STYLE = -16
WS_POPUP = 0x80000000
WS_VISIBLE = 0x10000000
WS_THICKFRAME = 0x00040000
WS_CAPTION = 0x00C00000
DPI_AWARENESS_PER_MONITOR_V2 = c.c_void_p(-4)
THREAD_SUSPEND_RESUME = 0x0002
SUSPEND_FAILED = 0xFFFFFFFF
GA_ROOT = 2
GW_HWNDNEXT = 2
DWMWA_CLOAKED = 14
# 撮る前に覆われていないかを見る点の、クライアント領域の角からの内側への距離（物理画素・Issue #140）。
COVER_INSET = 8
# 前景を取り損ねるのは珍しくない（他のプロセスが入力を握っている間は OS が断る）ので数回試す。
FOREGROUND_ATTEMPTS = 3


class WindowUnavailable(RuntimeError):
    """The editor did not put a window on this desktop; the caller decides whether that is fatal."""


class WindowCovered(RuntimeError):
    """Another top-level window owns a point of the client area, so a capture would read its pixels.

    Issue #140: two verify-window runs on one desktop both raise their editor to HWND_TOPMOST at the
    same place, and the screen read-back then pictures whichever is on top.
    """

    def __init__(self, other: int, class_name: str, pid: int, point: tuple[int, int]):
        super().__init__(f"another window covers the capture: {class_name} pid {pid}")
        self.other, self.class_name, self.pid, self.point = other, class_name, pid, point

    def report(self) -> dict:
        return {"class": self.class_name, "pid": self.pid, "hwnd": self.other,
                "point": list(self.point)}


def become_dpi_aware(library=user) -> None:
    """Per-monitor v2, so client sizes and DPI read back the way the editor sees them.

    A process can declare it once. --pair measures several legs in one process (#2286), so a
    refused declaration passes only when this thread already is per-monitor v2.
    """
    if library.SetProcessDpiAwarenessContext(DPI_AWARENESS_PER_MONITOR_V2):
        return
    assert library.AreDpiAwarenessContextsEqual(library.GetThreadDpiAwarenessContext(),
                                                DPI_AWARENESS_PER_MONITOR_V2)


def rectangle(window, getter) -> list[int]:
    bounds = w.RECT()
    assert getter(window, c.byref(bounds))
    return [bounds.left, bounds.top, bounds.right, bounds.bottom]


def forget_session(environment: dict) -> bool:
    """Delete the previous tab list (NeNeNib/session.v1) of the profile the environment names.

    A tool starts from its own profile, so a list left by an earlier run must not come back in the
    next start (ADR 0059 decision 7). Nothing is deleted when the environment's LOCALAPPDATA is this
    process's own: that is the user's real list, not a tool profile. Returns whether it deleted.
    The history and bookmarks (history.v1 / bookmarks.v1 / folders.v1) are cleared with it
    (ADR 0060 / 0063 / 0198), and so is the window position (window.v1, ADR 0199) so that a test
    window never opens where an earlier run closed it,
    and so is the autosave folder (ADR 0137): a remnant left by a killed run would put up the
    startup question in the next tool's start.
    """
    profile = environment.get("LOCALAPPDATA")
    own = os.environ.get("LOCALAPPDATA")
    if not profile:
        return False
    if own and os.path.normcase(os.path.abspath(profile)) == os.path.normcase(os.path.abspath(own)):
        return False
    deleted = False
    for name in ("session.v2", "session.v1", "history.v1", "bookmarks.v1", "folders.v1",
                 "window.v1"):
        listed = Path(profile) / "NeNeNib" / name
        if listed.is_file():
            listed.unlink()
            deleted = True
    autosave = Path(profile) / "NeNeNib" / "autosave"
    if autosave.is_dir():
        shutil.rmtree(autosave)
        deleted = True
    return deleted


# settings.v9 の全部の鍵と、設定ファイルの無い起動と同じ値（ADR 0170 決定 3 と 2026-11-16・2026-12-09・2026-12-23 の
# 追補・#1041・#1380・#1668・ADR 0192 の決定 1・ADR 0193 の決定 4 と 2026-11-24 の追補 2・ADR 0196 の 2026-12-09 の追補・
# #2457）。書くのは道具の profile だけで、利用者の本物の設定には書かない。製品は v9 → v8 → v7 → … の順に読むので、道具も
# v9 を書く（古い版を書くと、同じ profile に残った新しい版に負けて黙って効かない・#1780）。製品の既定と違う値は 2 つ:
# clipboard は空（オフ）を書く: 道具が Vim の y d x を打っても施主の本物のクリップボードを書き換えない（ADR 0051 の
# 2026-12-09 の追補の 4）。vim_keys は vim を書く: Vim のモードを初めてオンにしたときの問い（後の段・D170）が道具の鍵の
# 検査を止めないように、答えた後の profile で起こす（#2457）。
SETTINGS_DEFAULTS = (("version", "9"), ("colorscheme", "system"),
                        ("font_family", "Cascadia Code"), ("font_size", "13.5"), ("guide", "on"),
                        ("wrap", "on"), ("ui_language", "system"), ("lsp", "off"),
                        ("explorer", "off"), ("root", ""), ("features", ""),
                        ("ignorecase", "off"), ("smartcase", "off"), ("relativenumber", "off"),
                        ("scrolloff", "0"), ("explorer_width", ""), ("autoindent", "off"),
                        ("finder_preview", "auto"), ("caret_motion", "off"),
                        ("caret_motion_time", "120"), ("caret_sparks", "off"),
                        ("pane_resize_step", "5"), ("pane_resize_step_vim", "off"),
                        ("indent_guide_style", "rainbow"), ("indent_guide_color_count", "4"),
                        ("indent_guide_highlight_current", "on"), ("indent_guide_width", "4"),
                        ("list_eol", "on"), ("list_tab", "on"), ("list_wide_space", "on"),
                        ("list_space", "trail"), ("shiftwidth", "8"), ("expandtab", "off"),
                        ("shiftround", "off"), ("softtabstop", "0"), ("smartindent", "off"),
                        ("whichwrap", "b,s"), ("clipboard", ""), ("tabstop", "8"),
                        ("vim_keys", "vim"))


# 製品が今の版で読み書きする設定ファイルの名前。道具が設定の置き場を決めるのはここと settings_path
# の 1 か所で、版が上がったとき（settings.v5・#1668・settings.v6・#1933・settings.v7・#1977・settings.v8・#1991・
# settings.v9・#2457）はこの名前だけを直す（#1784）。道具は今の版の 1 つだけを書くので、v7 を読まない exe（1.2.0 と #1977 より前の main）を道具で動かすと
# 書いた設定は効かず既定のまま動く（minimap・lsp のベンチや verify-settings.py。古い exe を測る道具は
# 今は無いので直さない・ADR 0192 の限界・#1956 の R5）。
SETTINGS_FILE = "settings.v9"


def settings_path(environment: dict) -> Path:
    """The settings file of the tool profile the environment names (it may not exist yet)."""
    return Path(environment["LOCALAPPDATA"]) / "NeNeNib" / SETTINGS_FILE


def wait_until(condition, seconds: float = 5.0, interval: float = 0.05):
    """Ask condition() again until it returns something true or seconds have passed.

    Returns the last value condition gave, so the caller's assert can say what it saw. This is a
    bounded retry on an observed state, not a longer sleep: it ends the moment the state holds and
    fails the way it did before (the caller asserts) once the limit is over (#1784).
    """
    deadline = time.monotonic() + seconds
    value = condition()
    while not value and time.monotonic() < deadline:
        time.sleep(interval)
        value = condition()
    return value


def read_settings_bytes(path: Path, seconds: float = 5.0) -> bytes | None:
    """The bytes of a file the product writes by replacing a temporary one (ADR 0135).

    A read that lands while the file is absent or being replaced (FileNotFoundError, or
    PermissionError on Windows) is asked again until seconds have passed; None if it never opened.
    """
    def attempt():
        try:
            return path.read_bytes()
        except OSError:
            return None
    return wait_until(attempt, seconds)


def settings_fields(path: Path, seconds: float = 5.0) -> dict[str, str]:
    """The key=value lines of the settings file, empty if it could not be read in seconds."""
    data = read_settings_bytes(path, seconds)
    if data is None:
        return {}
    return dict(line.split("=", 1) for line in data.decode("utf-8").splitlines() if "=" in line)


def await_setting(path: Path, key: str, accepts, seconds: float = 5.0) -> str | None:
    """Wait until accepts(value of key) holds in the saved file; return the last value seen (or None)."""
    seen = []

    def attempt():
        fields = settings_fields(path, 0.0)
        seen[:] = [fields.get(key)]
        return key in fields and accepts(fields[key])
    wait_until(attempt, seconds)
    return seen[0] if seen else None


def await_text(path: Path, expected: str, seconds: float = 5.0) -> str | None:
    """Wait until the UTF-8 text of path is expected (a save finishing, or a file being replaced
    under the reader); return the last text seen, None if it never opened (#1784)."""
    seen = []

    def attempt():
        try:
            seen[:] = [path.read_text(encoding="utf-8")]
        except OSError:
            return False
        return seen[0] == expected
    wait_until(attempt, seconds)
    return seen[0] if seen else None


def write_settings(environment: dict, changed: dict[str, str] | None = None,
                   lsp_commands: dict[str, str] | None = None) -> Path:
    """Write NeNeNib/settings.v9 of the tool profile the environment names; return its path.

    Every fixed key is written with the value an editor without a settings file uses, except the
    ones named in changed; lsp_commands adds one lsp.<language>.command line per language (ADR
    0160 decision 7), whose language is the name language_name gives (cpp, python, ...). The
    user's own profile is refused the same way forget_session refuses it (#995 L1d).
    """
    profile = environment.get("LOCALAPPDATA")
    own = os.environ.get("LOCALAPPDATA")
    if not profile or (own and os.path.normcase(os.path.abspath(profile))
                       == os.path.normcase(os.path.abspath(own))):
        raise AssertionError("write_settings only writes a tool profile, not the user's own")
    fields = dict(SETTINGS_DEFAULTS)
    unknown = set(changed or {}) - set(fields)
    if unknown:
        raise AssertionError(f"settings.v9 has no key {sorted(unknown)}")
    fields.update(changed or {})
    lines = [f"{key}={value}" for key, value in fields.items()]
    lines += [f"lsp.{language}.command={command}"
              for language, command in sorted((lsp_commands or {}).items())]
    path = settings_path(environment)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return path


class PROCESSENTRY32W(c.Structure):
    _fields_ = [
        ("dwSize", w.DWORD), ("cntUsage", w.DWORD), ("th32ProcessID", w.DWORD),
        ("th32DefaultHeapID", c.c_size_t), ("th32ModuleID", w.DWORD), ("cntThreads", w.DWORD),
        ("th32ParentProcessID", w.DWORD), ("pcPriClassBase", w.LONG), ("dwFlags", w.DWORD),
        ("szExeFile", w.WCHAR * 260),
    ]


TH32CS_SNAPPROCESS = 0x2
INVALID_HANDLE = w.HANDLE(-1).value
api(kernel, "CreateToolhelp32Snapshot", w.HANDLE, w.DWORD, w.DWORD)
api(kernel, "Process32FirstW", w.BOOL, w.HANDLE, c.POINTER(PROCESSENTRY32W))
api(kernel, "Process32NextW", w.BOOL, w.HANDLE, c.POINTER(PROCESSENTRY32W))


def child_names(pid: int) -> list[str]:
    """The executable names of the running processes whose parent is pid (e.g. a language server)."""
    snapshot = kernel.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    if not snapshot or snapshot == INVALID_HANDLE:
        return []
    try:
        entry = PROCESSENTRY32W()
        entry.dwSize = c.sizeof(PROCESSENTRY32W)
        names = []
        found = kernel.Process32FirstW(snapshot, c.byref(entry))
        while found:
            if entry.th32ParentProcessID == pid:
                names.append(entry.szExeFile)
            found = kernel.Process32NextW(snapshot, c.byref(entry))
        return names
    finally:
        kernel.CloseHandle(snapshot)


def owned_window(pid: int, class_name: str) -> int:
    """The first visible window of this class owned by this process, or 0 (#448)."""
    child = None
    while True:
        child = user.FindWindowExW(None, child, class_name, None)
        if not child:
            return 0
        owner = w.DWORD()
        user.GetWindowThreadProcessId(child, c.byref(owner))
        if owner.value == pid and user.IsWindowVisible(child):
            return child


# 設定ファイルを書かずに起こした窓（start の bare_profile）。鍵を送る口（press・write_text・SendInput
# の口）はここに在る窓へ送らずに落ちる（ADR 0051 の 2026-12-09 の追補・設計席の裁定 2026-12-10）。
BARE_WINDOWS: set[int] = set()


def refuse_bare(window) -> None:
    """Fail before a key reaches a window started with bare_profile (its clipboard is shared)."""
    if window in BARE_WINDOWS:
        raise AssertionError("a window started with bare_profile takes no keys: its profile has no "
                             "settings file, so Vim's y d x would write the real clipboard")


def settings_files(environment: dict, versions: str = "1-9") -> list[Path]:
    """The settings files (settings.v<N> and their .lock) of the tool profile, for N in versions."""
    folder = settings_path(environment).parent
    return sorted(path for pattern in (f"settings.v[{versions}]", f"settings.v[{versions}].lock")
                  for path in folder.glob(pattern) if path.is_file())


def clear_settings(environment: dict, versions: str, what: str | None) -> None:
    """Delete the tool profile's settings.v<N> files and locks for N in versions (#2460 review).

    The user's own profile is never cleared: with what named the start is refused, without it the
    files are left alone (a start over the user's own profile writes nothing either).
    """
    own = os.environ.get("LOCALAPPDATA")
    if own and os.path.normcase(os.path.abspath(environment["LOCALAPPDATA"])) == \
            os.path.normcase(os.path.abspath(own)):
        if what is None:
            return
        raise AssertionError(f"{what} only starts a tool profile, not the user's own")
    for path in settings_files(environment, versions):
        path.unlink(missing_ok=True)


def prepare_settings(environment: dict, bare_profile: bool, legacy_profile: bool = False) -> None:
    """Make the tool profile's settings fit the start (the design seat's ruling of 2026-12-10).

    By default the profile holds settings.v9 with the clipboard shared off before the editor starts.
    The tool owns this profile, so the start first deletes every older version it holds
    (settings.v1 ... v8 and their locks, the design seat's ruling on the #2460 review): a profile
    kept from an older tool (out/speed/profile) neither stops the start nor hides under v9. Then
    v9 is written with every key at the value of an editor without a settings file (clipboard
    empty, vim_keys=vim) when the profile has none, and a file the caller wrote (write_settings,
    or its own bytes) is kept as long as it says clipboard= (empty).
    bare_profile deletes every settings file of this profile instead (settings.v1 ... v9 and their
    locks) and writes nothing, as the startup and open benches are measured without a settings
    file: a v8 left behind would otherwise be read and the bench would silently start with
    settings. Nothing may send keys to that window.
    legacy_profile (the design seat's answer of 2026-12-10) is for the checks that read an older
    version on purpose (verify-settings --only unchanged-size, verify-user-themes --only
    saved-error): the profile must hold an older settings.v1 ... v8 and no settings.v9, and nothing
    is written or deleted. An older version reads with the clipboard shared, and no version stores
    the edit mode, so the window starts in the ordinary mode where the clipboard is not shared;
    such a check must not switch the window to Vim.
    """
    path = settings_path(environment)
    if bare_profile and legacy_profile:
        raise AssertionError("bare_profile and legacy_profile are different starts")
    if legacy_profile:
        older = sorted(other.name for other in path.parent.glob("settings.v[1-8]"))
        if path.exists() or not older:
            raise AssertionError(f"legacy_profile needs an older settings file and no {SETTINGS_FILE}")
        return
    if bare_profile:
        clear_settings(environment, "1-9", "bare_profile")
        return
    clear_settings(environment, "1-8", None)
    if not path.is_file():
        write_settings(environment)
        return
    shared = settings_fields(path, 0.0).get("clipboard")
    if shared != "":
        raise AssertionError(f"{path} must say clipboard= (empty) for a tool start, not {shared!r}")


def tool_home(environment: dict) -> dict:
    """The environment a tool start gives the editor: USERPROFILE is the tool profile too (#2373).

    The editor reads the hand-written customization file from %USERPROFILE%\\.nibrc, else
    %USERPROFILE%\\.config\\nib\\nibrc (ADR 0206 decision 1), the same way it reads every other
    file of its own from an environment variable. A tool start already points LOCALAPPDATA (and
    APPDATA) at its own profile; pointing USERPROFILE at the same folder keeps the user's real
    .nibrc out of the checks and the speed benches, with no switch of the product's own. A
    profile holds no .nibrc unless the caller wrote one there. The user's own LOCALAPPDATA is
    left as it is (that start is the user's real environment).
    """
    profile = environment.get("LOCALAPPDATA")
    own = os.environ.get("LOCALAPPDATA")
    if not profile or (own and os.path.normcase(os.path.abspath(profile)) ==
                       os.path.normcase(os.path.abspath(own))):
        return environment
    return dict(environment, USERPROFILE=str(profile))


def start(executable: Path, environment: dict, arguments: list[str] | None = None,
          seconds: float = 5.0, *, keep_session: bool = False,
          bare_profile: bool = False,
          legacy_profile: bool = False) -> tuple[subprocess.Popen, int, list[int]]:
    """Return the process, its window, and the window rectangle as first seen.

    The profile's previous tab list is deleted first unless keep_session is set (only the checks of
    restoring itself keep it, Issue #253). The profile's settings get the clipboard shared off first
    (prepare_settings); bare_profile starts without a settings file instead and is only for the
    benches that send the window no key (startup and open), which refuse_bare enforces;
    legacy_profile starts the older settings file the caller wrote, untouched.
    """
    prepare_settings(environment, bare_profile, legacy_profile)
    if not keep_session:
        forget_session(environment)
    process = subprocess.Popen([str(executable), *(arguments or [])],
                               env=tool_home(environment))
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        window = owned_window(process.pid, WINDOW_CLASS)
        if window:
            if bare_profile:
                BARE_WINDOWS.add(window)
            return process, window, rectangle(window, user.GetWindowRect)
        if process.poll() is not None:
            raise WindowUnavailable(f"NeNeNib exited before showing a window: {process.returncode}")
        time.sleep(0.05)
    stop(process)
    raise WindowUnavailable(f"NeNeNib did not create its window within {seconds} seconds")


def stop(process) -> None:
    """Kill a process that is still running; a run that ends here wrote no measurement file."""
    if process.poll() is None:
        process.terminate()
        process.wait(timeout=5)


def raise_window(window) -> None:
    """Put the window on top, so DXGI is not presenting into an occluded swap chain.

    An occluded window is throttled by the compositor, which shows up as whole vsyncs of jitter in
    anything that measures Present. Raising it is how eng/verify-window.py reads pixels back too.
    """
    assert user.SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE_NOSIZE_SHOW)


def close(window) -> None:
    """Ask the window to close the way the caption button does."""
    assert user.PostMessageW(window, WM_CLOSE, 0, 0)


def ask_hit(window, x: int, y: int) -> int:
    """Ask the window procedure what is at a client point, without moving the real pointer."""
    point = w.POINT(x, y)
    assert user.ClientToScreen(window, c.byref(point))
    return int(user.SendMessageW(window, WM_NCHITTEST, 0, (point.y << 16) | (point.x & 0xFFFF)))


def click(window, x: int, y: int) -> None:
    """Post a left click at a client point; the real pointer is never touched."""
    packed = (y << 16) | (x & 0xFFFF)
    assert user.PostMessageW(window, WM_LBUTTONDOWN, 1, packed)
    assert user.PostMessageW(window, WM_LBUTTONUP, 0, packed)


def double_click(window, x: int, y: int, triple: bool = False) -> None:
    """Post a left double click (and a third press when triple) at a client point.

    The window class has CS_DBLCLKS, so the OS sends the second press as WM_LBUTTONDBLCLK; posting it
    directly needs no real pointer and no timing from the OS. The third press is an ordinary
    WM_LBUTTONDOWN that the window counts by GetMessageTime (Issue #1250)."""
    packed = (y << 16) | (x & 0xFFFF)
    assert user.PostMessageW(window, WM_LBUTTONDOWN, 1, packed)
    assert user.PostMessageW(window, WM_LBUTTONUP, 0, packed)
    assert user.PostMessageW(window, WM_LBUTTONDBLCLK, 1, packed)
    assert user.PostMessageW(window, WM_LBUTTONUP, 0, packed)
    if triple:
        assert user.PostMessageW(window, WM_LBUTTONDOWN, 1, packed)
        assert user.PostMessageW(window, WM_LBUTTONUP, 0, packed)


def press(window, key: int, times: int = 1) -> None:
    """Post WM_KEYDOWN; no modifier state is involved, so no real key is ever pressed."""
    refuse_bare(window)
    for _ in range(times):
        assert user.PostMessageW(window, WM_KEYDOWN, key, 1)


def write_text(window, text: str) -> None:
    """Post WM_CHAR for each UTF-16 unit, the way TranslateMessage would."""
    refuse_bare(window)
    for character in text:
        assert user.PostMessageW(window, WM_CHAR, ord(character), 1)


def post_together(window, posting) -> bool:
    """Run posting() with the window's thread held, so every message lands before any is read.

    Posting one message at a time from Python is slower than a Release editor drains its queue, so
    without this a "burst" is read as it arrives and the measurement becomes the poster's speed
    rather than the editor's coalescing (ADR 0011 decision 6). Returns whether the hold took.
    """
    # 返り値がスレッド、出力引数がプロセス。取り違えると無関係なスレッドを止めることになる。
    thread = user.GetWindowThreadProcessId(window, None)
    handle = kernel.OpenThread(THREAD_SUSPEND_RESUME, False, thread) if thread else None
    if not handle:
        posting()
        return False
    held = kernel.SuspendThread(handle) != SUSPEND_FAILED
    try:
        posting()
    finally:
        if held:
            kernel.ResumeThread(handle)
        kernel.CloseHandle(handle)
    return held


def window_title(window) -> str:
    """The タスクバー title, which is "<tab title> - NeNe Nib" (ADR 0010 decision 13)."""
    buffer = c.create_unicode_buffer(512)
    user.GetWindowTextW(window, buffer, len(buffer))
    return buffer.value


def covered_by(window) -> str | None:
    """The title of the window that owns the centre of this one's client area, or None if it is ours.

    Both scripts that read something back through the screen need the same question answered: is
    the surface under the centre of the client area really this window? eng/verify-window.py reads
    pixels there, and eng/measure-speed.py measures a window the compositor must not be throttling
    (Issue #30). Nothing here judges; the caller decides what a covered window means for it.
    The centre and the comparison are assert_uncovered's own (cover_points, root_at, first_cover),
    so the two never disagree about whose surface a point is (Issue #140).
    """
    client = rectangle(window, user.GetClientRect)
    centre = cover_points(client[2] - client[0], client[3] - client[1])[0]
    other = root_at(window, *centre)
    if first_cover(int(window), [other]) is None:
        return None
    return window_title(other) if other else "no window at that point"


def cover_points(width: int, height: int, inset: int = COVER_INSET) -> list[tuple[int, int]]:
    """The client points assert_uncovered asks about: the centre, then one inside each corner."""
    right, bottom = max(width - 1 - inset, 0), max(height - 1 - inset, 0)
    left, top = min(inset, right), min(inset, bottom)
    return [(width // 2, height // 2), (left, top), (right, top), (left, bottom), (right, bottom)]


def first_cover(ours: int, occupants: list[int]) -> int | None:
    """The index of the first root window that is not ours (0, no window at all, counts), or None."""
    for index, occupant in enumerate(occupants):
        if occupant != ours:
            return index
    return None


def root_at(window, x: int, y: int) -> int:
    """The top-level window WindowFromPoint finds at a client point of this window (0 if none)."""
    point = w.POINT(x, y)
    assert user.ClientToScreen(window, c.byref(point))
    hit = user.WindowFromPoint(point)
    root = int(user.GetAncestor(hit, GA_ROOT) or 0) if hit else 0
    return visible_root(root, point) if root and cloaked(root) else root


def cloaked(window: int) -> bool:
    """Whether the shell hides this window from the screen (DWMWA_CLOAKED is set, Issue #938)."""
    value = w.DWORD()
    result = dwm.DwmGetWindowAttribute(window, DWMWA_CLOAKED, c.byref(value), c.sizeof(value))
    return result == 0 and value.value != 0


def visible_root(cloaked_root: int, point: w.POINT) -> int:
    """The first window below a cloaked root in Z order that is shown at this screen point (0 if none).

    WindowFromPoint can answer with a window the shell has cloaked (an explorer
    ApplicationFrameWindow, Issue #938): it draws no pixels, so the window that the screen
    read-back pictures is the next visible, uncloaked one whose rectangle holds the point.
    """
    candidate = user.GetWindow(cloaked_root, GW_HWNDNEXT)
    while candidate:
        rect = w.RECT()
        if (user.IsWindowVisible(candidate) and not cloaked(int(candidate))
                and user.GetWindowRect(candidate, c.byref(rect))
                and rect.left <= point.x < rect.right and rect.top <= point.y < rect.bottom):
            return int(candidate)
        candidate = user.GetWindow(candidate, GW_HWNDNEXT)
    return 0


def assert_uncovered(window, region: tuple[int, int, int, int] | None = None) -> None:
    """Raise WindowCovered unless this window owns the centre and the four corners of its client.

    Every capture goes through here first (Issue #140), so a picture of someone else's window is
    never saved as ours; the caller turns the exception into its own failure report. A region
    (client [left, top, right, bottom]) asks about the part of the picture the caller reads
    instead of the whole client (Issue #938: the IME's candidate surface sits below the caret).
    """
    if region is None:
        client = rectangle(window, user.GetClientRect)
        points = cover_points(client[2] - client[0], client[3] - client[1])
    else:
        left, top, right, bottom = region
        points = [(left + x, top + y) for x, y in cover_points(right - left, bottom - top)]
    occupants = [root_at(window, x, y) for x, y in points]
    index = first_cover(int(window), occupants)
    if index is None:
        return
    other = occupants[index]
    name, owner = c.create_unicode_buffer(256), w.DWORD()
    if other:
        user.GetClassNameW(other, name, len(name))
        user.GetWindowThreadProcessId(other, c.byref(owner))
    raise WindowCovered(other, name.value or "no window", owner.value, points[index])


def tick_autosave(window) -> None:
    """Post the autosave timer's WM_TIMER, so the 30-second tick comes now (ADR 0137 decision 8)."""
    assert user.PostMessageW(window, WM_TIMER, AUTOSAVE_TIMER, 0)


def dialog_text(dialog) -> str:
    """The message of a MessageBoxW (its static text control is 0xFFFF)."""
    buffer = c.create_unicode_buffer(512)
    c.windll.user32.GetDlgItemTextW(w.HWND(dialog), 0xFFFF, buffer, len(buffer))
    return buffer.value


def owned_dialog(pid: int) -> int:
    """The visible MessageBoxW of that process, if one is up."""
    return owned_window(pid, DIALOG_CLASS)


def await_dialog(process, seconds: float = 2.5) -> int:
    """The MessageBox that process puts up within the window, or 0 if it puts none up."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        dialog = owned_dialog(process.pid)
        if dialog:
            return dialog
        if process.poll() is not None:
            return 0
        time.sleep(0.05)
    return 0


def dialog_closed(dialog, seconds: float = 3.0) -> bool:
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if not user.IsWindow(dialog) or not user.IsWindowVisible(dialog):
            return True
        time.sleep(0.05)
    return False


def dismiss_dialog(process, button: int, seconds: float = 2.5) -> bool:
    """Press one button of the unsaved confirmation; the real keyboard is never touched.

    The unsaved confirmation is a TaskDialog (its #32770 holds a DirectUIHWND), which does not
    take a posted WM_COMMAND, so it is pressed with TDM_CLICK_BUTTON; a MessageBox takes WM_COMMAND.
    Both use the same IDYES / IDNO / IDCANCEL ids (ADR 0133, addendum #1282).
    The kind is read from the DirectUIHWND child when the dialog is first seen; if a TaskDialog
    were seen before that child exists, the WM_COMMAND is ignored and dialog_closed fails the
    caller (it never passes by mistake). The callers do not pass the kind (PR #1295, review L1).
    """
    dialog = await_dialog(process, seconds)
    if not dialog:
        return False
    task_dialog = bool(user.FindWindowExW(dialog, None, "DirectUIHWND", None))
    assert user.PostMessageW(dialog, TDM_CLICK_BUTTON if task_dialog else WM_COMMAND, button, 0)
    assert dialog_closed(dialog), "the confirmation did not take the answer"
    return True


def answer_question(process, yes: bool, seconds: float = 2.5) -> bool:
    """Answer the grid question of that process (a TaskDialog, ADR 0140 addendum 2026-12-30).

    The question is found by its class and process (owned_window) and answered with a posted
    IDYES or IDNO; the real keyboard is never touched. Its buttons take no key or mouse for the
    first half second, but TDM_CLICK_BUTTON answers even then, so the tool does not wait for them.
    Returns whether a question came up.
    """
    return dismiss_dialog(process, IDYES if yes else IDNO, seconds)


def acknowledge_dialog(process, seconds: float = 2.5) -> bool:
    """A MessageBox with one button has one answer, so closing it is that answer."""
    dialog = await_dialog(process, seconds)
    if not dialog:
        return False
    assert user.PostMessageW(dialog, WM_CLOSE, 0, 0)
    assert dialog_closed(dialog), "the reported reason could not be dismissed"
    return True


def key_input(key: int, flags: int) -> INPUT:
    record = INPUT()
    record.kind = INPUT_KEYBOARD
    record.payload.ki = KEYBDINPUT(key, 0, flags, 0, None)
    return record


def utf16_units(text: str) -> list[int]:
    """The UTF-16 code units of text (a character outside the BMP gives its surrogate pair)."""
    data = text.encode("utf-16-le")
    return [int.from_bytes(data[index:index + 2], "little") for index in range(0, len(data), 2)]


def unicode_input(unit: int, flags: int) -> INPUT:
    record = INPUT()
    record.kind = INPUT_KEYBOARD
    record.payload.ki = KEYBDINPUT(0, unit, KEYEVENTF_UNICODE | flags, 0, None)
    return record


def type_through_input(window, text: str) -> bool:
    """Type text through the raw input queue (VK_PACKET), behind any chord already sent there."""
    refuse_bare(window)
    if not take_foreground(window):
        return False
    units = utf16_units(text)
    records = (INPUT * (2 * len(units)))(
        *[record for unit in units for record in (unicode_input(unit, 0),
                                                   unicode_input(unit, KEYEVENTF_KEYUP))])
    return user.SendInput(len(records), c.byref(records), c.sizeof(INPUT)) == len(records)


def press_through_input(window, key: int) -> bool:
    """One key down and up through the raw input queue, behind any chord already sent there."""
    refuse_bare(window)
    if not take_foreground(window):
        return False
    records = (INPUT * 2)(key_input(key, 0), key_input(key, KEYEVENTF_KEYUP))
    return user.SendInput(len(records), c.byref(records), c.sizeof(INPUT)) == len(records)


def take_foreground(window, attempts: int = FOREGROUND_ATTEMPTS) -> bool:
    """SetForegroundWindow is refused unless we share the input queue of the current foreground."""
    for _ in range(attempts):
        if user.GetForegroundWindow() == window:
            return True
        foreground = user.GetForegroundWindow()
        theirs = user.GetWindowThreadProcessId(foreground, None) if foreground else 0
        ours = kernel.GetCurrentThreadId()
        attached = bool(theirs) and bool(user.AttachThreadInput(ours, theirs, True))
        user.BringWindowToTop(window)
        user.SetForegroundWindow(window)
        if attached:
            user.AttachThreadInput(ours, theirs, False)
        time.sleep(0.5)
    return user.GetForegroundWindow() == window


def send_keys(window, keys: list[int]) -> bool:
    """Real keystrokes through the raw input queue, so an IME can process them (ADR 0014).

    Posted messages never reach the IME: the window manager offers a key to ImmProcessKey only for
    input the queue really carried, so WM_IME_COMPOSITION cannot be provoked with PostMessageW.
    The pointer is never touched and the foreground is taken the same way press_chord takes it;
    when the session refuses the foreground this returns False and the caller records that.
    """
    refuse_bare(window)
    if not take_foreground(window):
        return False
    records = (INPUT * (2 * len(keys)))()
    for index, key in enumerate(keys):
        records[2 * index] = key_input(key, 0)
        records[2 * index + 1] = key_input(key, KEYEVENTF_KEYUP)
    return user.SendInput(len(records), c.byref(records), c.sizeof(INPUT)) == len(records)


def press_chord(window, modifier: int, key: int) -> bool:
    """Ctrl+key through the raw input queue; posted messages cannot carry the modifier."""
    return press_combination(window, [modifier], key)


def press_combination(window, modifiers: list[int], key: int) -> bool:
    """Several modifiers held around one key (Ctrl+Shift+Tab), through the raw input queue."""
    refuse_bare(window)
    if not take_foreground(window):
        return False
    records = (INPUT * (2 * len(modifiers) + 2))(
        *[key_input(modifier, 0) for modifier in modifiers], key_input(key, 0),
        key_input(key, KEYEVENTF_KEYUP),
        *[key_input(modifier, KEYEVENTF_KEYUP) for modifier in reversed(modifiers)])
    return user.SendInput(len(records), c.byref(records), c.sizeof(INPUT)) == len(records)


def press_held_down(window, modifiers: list[int], key: int, downs: int) -> bool:
    """Hold the modifiers and put the key down `downs` times before one key up (Issue #771).

    The second and later downs arrive with the previous-state bit (bit 30) set, as an auto-repeat
    of a long press does.
    """
    refuse_bare(window)
    if not take_foreground(window):
        return False
    records = (INPUT * (2 * len(modifiers) + downs + 1))(
        *[key_input(modifier, 0) for modifier in modifiers],
        *[key_input(key, 0) for _ in range(downs)], key_input(key, KEYEVENTF_KEYUP),
        *[key_input(modifier, KEYEVENTF_KEYUP) for modifier in reversed(modifiers)])
    return user.SendInput(len(records), c.byref(records), c.sizeof(INPUT)) == len(records)


def press_held_repeat(window, modifiers: list[int], key: int, times: int) -> bool:
    """Hold the modifiers, press the key `times` times, then release the modifiers (Issue #248).

    Ctrl+Tab walks the tabs in recently used order while Ctrl stays down and settles only when
    Ctrl comes up (ADR 0058), so Ctrl held over two Tabs reaches the third tab in that order.
    """
    refuse_bare(window)
    if not take_foreground(window):
        return False
    records = (INPUT * (2 * len(modifiers) + 2 * times))(
        *[key_input(modifier, 0) for modifier in modifiers],
        *[record for _ in range(times)
          for record in (key_input(key, 0), key_input(key, KEYEVENTF_KEYUP))],
        *[key_input(modifier, KEYEVENTF_KEYUP) for modifier in reversed(modifiers)])
    return user.SendInput(len(records), c.byref(records), c.sizeof(INPUT)) == len(records)


def capture(window, region: tuple[int, int, int, int] | None = None) -> tuple[int, int, bytes]:
    """Read the composed client area back from the screen device context (top-down BGRA).

    It copies what the compositor shows, so another window over the editor would end up in the
    picture; callers raise the window first, and assert_uncovered refuses the capture otherwise.
    The region, when given, is the client part the caller reads and the only part checked.
    """
    assert_uncovered(window, region)
    client = rectangle(window, user.GetClientRect)
    width, height = client[2] - client[0], client[3] - client[1]
    origin = w.POINT(0, 0)
    assert user.ClientToScreen(window, c.byref(origin))
    screen = user.GetDC(None)
    memory = gdi.CreateCompatibleDC(screen)
    bitmap = gdi.CreateCompatibleBitmap(screen, width, height)
    previous = gdi.SelectObject(memory, bitmap)
    try:
        assert gdi.BitBlt(memory, 0, 0, width, height, screen, origin.x, origin.y, SRCCOPY)
        assert gdi.GdiFlush()
        info = BITMAPINFO()
        info.bmiHeader.biSize = c.sizeof(BITMAPINFOHEADER)
        info.bmiHeader.biWidth = width
        info.bmiHeader.biHeight = -height
        info.bmiHeader.biPlanes = 1
        info.bmiHeader.biBitCount = 32
        info.bmiHeader.biCompression = 0
        pixels = (c.c_ubyte * (width * height * 4))()
        assert gdi.GetDIBits(memory, bitmap, 0, height, pixels, c.byref(info), 0) == height
        return width, height, bytes(pixels)
    finally:
        gdi.SelectObject(memory, previous)
        gdi.DeleteObject(bitmap)
        gdi.DeleteDC(memory)
        user.ReleaseDC(None, screen)


def png_chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def write_png(path: Path, width: int, height: int, bgra: bytes) -> None:
    """Top-down BGRA to an 8-bit RGB PNG with the standard library alone (zlib, no dependency)."""
    assert len(bgra) == width * height * 4, "the pixel buffer does not match the size"
    rows = []
    for y in range(height):
        row = bgra[y * width * 4:(y + 1) * width * 4]
        rgb = bytearray(width * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = row[2::4], row[1::4], row[0::4]
        rows.append(b"\x00" + bytes(rgb))
    header = struct.pack(">IIBBBBB", width, height, 8, PNG_RGB, 0, 0, 0)
    Path(path).write_bytes(PNG_SIGNATURE + png_chunk(b"IHDR", header)
                           + png_chunk(b"IDAT", zlib.compress(b"".join(rows), 6))
                           + png_chunk(b"IEND", b""))


def read_png(path: Path) -> tuple[int, int, bytes]:
    """Read back only the shape write_png writes (8-bit RGB, filter 0, no interlace) as RGB bytes."""
    data = Path(path).read_bytes()
    if not data.startswith(PNG_SIGNATURE):
        raise ValueError(f"{path}: not a PNG")
    offset, header, compressed = len(PNG_SIGNATURE), None, []
    while offset + 12 <= len(data):
        (length,) = struct.unpack(">I", data[offset:offset + 4])
        kind = data[offset + 4:offset + 8]
        body = data[offset + 8:offset + 8 + length]
        (checksum,) = struct.unpack(">I", data[offset + 8 + length:offset + 12 + length])
        if zlib.crc32(kind + body) != checksum:
            raise ValueError(f"{path}: the {kind!r} chunk fails its CRC")
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        if kind == b"IDAT":
            compressed.append(body)
        if kind == b"IEND":
            break
        offset += 12 + length
    if header is None:
        raise ValueError(f"{path}: no IHDR")
    width, height, depth, colour, method, filtering, interlace = header
    if (depth, colour, method, filtering, interlace) != (8, PNG_RGB, 0, 0, 0):
        raise ValueError(f"{path}: only 8-bit RGB without interlace is read here")
    raw = zlib.decompress(b"".join(compressed))
    stride = width * 3 + 1
    if len(raw) != stride * height:
        raise ValueError(f"{path}: the image data does not match {width}x{height}")
    rows = []
    for y in range(height):
        row = raw[y * stride:(y + 1) * stride]
        if row[0] != 0:
            raise ValueError(f"{path}: only filter 0 is read here")
        rows.append(row[1:])
    return width, height, b"".join(rows)


def capture_png(window, path: Path) -> tuple[int, int]:
    """capture() written as a PNG; returns the size that was saved."""
    width, height, pixels = capture(window)
    write_png(path, width, height, pixels)
    return width, height


def parse_keys(text: str) -> list[tuple[str, object]]:
    """The fixture notation (ihello<Esc>) as ("text", str) / ("key", vk) / ("chord", vk) steps."""
    steps: list[tuple[str, object]] = []
    index = 0
    while index < len(text):
        if text[index] == "<":
            end = text.find(">", index)
            name = text[index:end + 1] if end >= 0 else text[index:]
            if name not in KEY_NAMES:
                raise ValueError(f"unknown key notation {name!r}; known: {', '.join(KEY_NAMES)}")
            steps.append(KEY_NAMES[name])
            index += len(name)
            continue
        if steps and steps[-1][0] == "text":
            steps[-1] = ("text", str(steps[-1][1]) + text[index])
        else:
            steps.append(("text", text[index]))
        index += 1
    return steps


def send_key_sequence(window, text: str) -> None:
    """Send the parsed steps in order.

    Plain text and keys are posted (WM_CHAR / WM_KEYDOWN) until the first chord. <C-v>, <C-S-Space>
    and <C-S-f> carry Ctrl, so they go through the raw input queue (SendInput) and need the
    foreground. GetMessage hands out posted messages before input, so a posted step after a chord
    would be read before the chord (#1772: `<C-S-f>needle` left the face at `!`). After the first
    chord every later step goes through the same input queue, which keeps the order without
    waiting on a clock.
    """
    queued = False
    for kind, value in parse_keys(text):
        if kind == "text" and queued:
            assert type_through_input(window, str(value)), "the foreground was refused for text"
        if kind == "text" and not queued:
            write_text(window, str(value))
        if kind == "key" and queued:
            assert press_through_input(window, int(value)), "the foreground was refused for a key"
        if kind == "key" and not queued:
            press(window, int(value))
        queued = queued or kind in ("chord", "shiftChord", "shiftChordHeld")
        if kind == "chord":
            assert press_chord(window, VK_CONTROL, int(value)), "the foreground was refused for Ctrl"
        if kind == "shiftChord":
            assert press_combination(window, [VK_CONTROL, VK_SHIFT], int(value)),                 "the foreground was refused for Ctrl+Shift"
        if kind == "shiftChordHeld":
            assert press_held_down(window, [VK_CONTROL, VK_SHIFT], int(value), 2),                 "the foreground was refused for Ctrl+Shift"
