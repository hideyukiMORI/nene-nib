"""Measure the CPU time the start screen's idle play costs (ADR 0203 decision 7.1, #2205).

Three phases, each on a fresh tool profile and its own process of the Release product:

  idle   idleplay on (the default), the start screen before the play: the window is quiet for
         --window seconds starting --settle seconds after the window appears.
  play   idleplay on, the same process: the window is measured again from --play-from seconds
         after the last input, when the play has started (it starts 5:00 to 5:30 after the last
         input: ten unchanged 30-second checks).
  off    idleplay off (features=no_idleplay), a new process: measured over the same span as play.

The number is the process CPU time (kernel + user, GetProcessTimes) over the span, and the CPU
share it is of one core. Nothing is judged here; the design seat reads the numbers.

The play needs the window in the foreground, the display on, AC power, no full screen app and no
input at all for more than five minutes (the last input is system wide: any key or mouse move on
the machine starts the count over). The script raises the window, takes the foreground once (the
play never starts in a window that is only on top) and then generates no input; each span also
waits its offset in wall time since the window came to the front. It
records the last input number before and after each span and marks the run invalid if it moved.
Raising a window takes the foreground, so run it only with the owner's consent and with no other
seat or build running (CLAUDE.md, "窓を最前面に出す確認と計測は、施主に確かめてから回す").

Python standard library and ctypes only.
"""

from __future__ import annotations

import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import shutil
import time

from window_driver import close, raise_window, start, stop, take_foreground, write_settings

ROOT = Path(__file__).resolve().parents[1]
user = c.WinDLL("user32", use_last_error=True)
kernel = c.WinDLL("kernel32", use_last_error=True)
kernel.GetTickCount.restype = w.DWORD
PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
TICKS_PER_SECOND = 10_000_000


class LASTINPUTINFO(c.Structure):
    _fields_ = [("cbSize", w.UINT), ("dwTime", w.DWORD)]


def last_input() -> int:
    """The system's last input number (GetLastInputInfo), or 0 when it cannot be read."""
    info = LASTINPUTINFO(c.sizeof(LASTINPUTINFO), 0)
    return int(info.dwTime) if user.GetLastInputInfo(c.byref(info)) else 0


def cpu_seconds(pid: int) -> float:
    """Kernel + user CPU time of the process so far."""
    handle = kernel.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not handle:
        raise RuntimeError(f"OpenProcess failed: {c.get_last_error()}")
    try:
        created, ended, kernel_time, user_time = (w.FILETIME() for _ in range(4))
        if not kernel.GetProcessTimes(handle, c.byref(created), c.byref(ended),
                                      c.byref(kernel_time), c.byref(user_time)):
            raise RuntimeError(f"GetProcessTimes failed: {c.get_last_error()}")
        total = 0
        for value in (kernel_time, user_time):
            total += (value.dwHighDateTime << 32) | value.dwLowDateTime
        return total / TICKS_PER_SECOND
    finally:
        kernel.CloseHandle(handle)


def span(pid: int, seconds: float) -> dict:
    """CPU time over a span of wall time with no input from this script."""
    before_input = last_input()
    before_cpu = cpu_seconds(pid)
    began = time.monotonic()
    time.sleep(seconds)
    used = cpu_seconds(pid) - before_cpu
    wall = time.monotonic() - began
    return {"wall_seconds": round(wall, 3), "cpu_seconds": round(used, 4),
            "cpu_percent_of_one_core": round(100.0 * used / wall, 3),
            "input_moved": last_input() != before_input}


def wait_quiet(seconds: float) -> None:
    """Sleep until the system has had no input for the given seconds (counting from now if it moves)."""
    while True:
        quiet = ((kernel.GetTickCount() - last_input()) & 0xFFFFFFFF) / 1000.0
        if quiet >= seconds:
            return
        time.sleep(min(seconds - quiet, 5.0))


def profile_environment(root: Path, name: str, features: str) -> dict:
    environment = dict(os.environ)
    profile = root / name
    shutil.rmtree(profile, ignore_errors=True)
    profile.mkdir(parents=True)
    environment["LOCALAPPDATA"] = str(profile)
    write_settings(environment, {"features": features})
    return environment


def run(executable: Path, root: Path, features: str, phases: list[tuple[str, float]],
        window: float) -> dict:
    """Start one process, raise it, and measure each phase at its offset after the last input."""
    environment = profile_environment(root, features or "default", features)
    process, handle, _ = start(executable, environment)
    results = {}
    try:
        raise_window(handle)
        results["took_foreground"] = bool(take_foreground(handle))
        shown = time.monotonic()
        for name, offset in phases:
            # The play counts ten 30-second checks of this window, so a machine that has been
            # untouched for hours still needs the wall time since the window came to the front.
            # Another window taking the foreground at any 30-second check starts the count over,
            # so the foreground is sampled every second while waiting, not only around the span.
            kept = True
            while time.monotonic() < shown + offset:
                kept = kept and user.GetForegroundWindow() == handle
                time.sleep(1.0)
            wait_quiet(offset)
            results[name] = span(process.pid, window)
            results[name]["foreground"] = kept and user.GetForegroundWindow() == handle
        close(handle)
        process.wait(timeout=10)
    finally:
        stop(process)
    return results


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--exe", type=Path, default=ROOT / "build-release" / "NeNeNib.exe")
    parser.add_argument("--profiles", type=Path, default=ROOT / "out" / "idle-play-cpu-profiles")
    parser.add_argument("--window", type=float, default=60.0, help="seconds of each span")
    parser.add_argument("--settle", type=float, default=15.0,
                        help="quiet seconds before the idle span")
    parser.add_argument("--play-from", type=float, default=345.0,
                        help="quiet seconds before the play and off spans (after 5:30)")
    parser.add_argument("--out", type=Path, default=ROOT / "out" / "idle-play-cpu.json")
    arguments = parser.parse_args()
    if not arguments.exe.is_file():
        print(f"no product at {arguments.exe}")
        return 2
    on = run(arguments.exe, arguments.profiles, "",
             [("idle", arguments.settle), ("play", arguments.play_from)], arguments.window)
    off = run(arguments.exe, arguments.profiles, "no_idleplay", [("off", arguments.play_from)],
              arguments.window)
    report = {**on, **off}
    report["valid"] = not any(phase["input_moved"] or not phase["foreground"]
                              for phase in report.values() if isinstance(phase, dict))
    arguments.out.parent.mkdir(parents=True, exist_ok=True)
    arguments.out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if report["valid"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
