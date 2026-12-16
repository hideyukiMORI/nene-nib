"""Measure the eight speed benches and compare them with this machine's reference (QLT-014).

ADR 0011: the editor marks milestones (Issue #19 added the eight startup stages to the original
input_received / frame_presented), the Win32 timing adapter turns them into a measurement file when
the process is started with --measure <out.json>, and this script starts the editor, drives it
through eng/window_driver.py, and reads the file back.

  startup-first-frame       process creation -> first frame_presented
  startup-window-shown      process creation -> first window_shown (ADR 0013: the window is shown
                            before the device is created, so this is when startup is
                            first seen; since #895 neither startup value covers activation,
                            which follows the first frame: see activationAfterFirstFrame)
  key-to-frame-single       one WM_CHAR -> the next frame_presented
  key-to-frame-burst-200    200 WM_CHAR posted at once -> the frame that finishes them
  open-large-file-16mib     the same startup measurement with a 16 MiB, 200,000 line argument
  key-to-frame-burst-200-16mib
                            the same 200 WM_CHAR after that 16 MiB document is open -> the frame
                            that finishes them (ADR 0044 decision 6: the burst over an empty
                            document never sees a large piece table or a long add buffer)
  key-to-frame-palette-5000  one WM_CHAR in Ctrl+P over a folder with 5000 files -> the next frame
                            (candidate arrival is assumed after a fixed wait, not observed)
  key-to-frame-single-long-line
                            the same trial as key-to-frame-single after a document of 1000 long
                            Japanese lines (#291's fixture, checked by SHA-256) is open; only its
                            single keystroke becomes a value (#298 / ADR 0075 decision 7)

Two optional giant benches run only when --bench names them (OPTIONAL_BENCHES, ADR 0138); the eight
above stay the default set and the only ones compare() judges. Two more optional benches open a
512 MiB and a 1 GiB document (open-large-file-512mib / -1gib, ADR 0159): process creation -> the
window title names the document, i.e. the read on the worker was adopted (polled by this script):

  open-giant-line-16mib     process creation -> the first frame that draws the body (body_presented,
                            after the grid question is answered) over a document that is one
                            16,800,000 byte ASCII line (minified JSON, no newline, checked by
                            SHA-256), with the startup breakdown; a run that presents no body
                            within LARGE_SECONDS is missing, not a traceback (#546). The time the
                            question waits for its answer (question_shown -> question_answered)
                            is taken out of the value and kept per trial as questionWaitMs; an exe
                            without those two marks keeps body_presented as is with a null (#689)
  key-to-frame-single-giant-line-16mib
                            the key-to-frame-single trial over that document without the 200
                            keystrokes: the warmup character and one more, each sent only after the
                            window thread went quiet, so the single is measured after the warmup's
                            frame; a single that is not answered within LARGE_SECONDS is missing

One more optional bench measures the Markdown preview (#818, ADR 0155) the same way: it runs only
when --bench names it, is never compared with the reference and is never adopted into it:

  key-to-frame-single-preview-open
                            the key-to-frame-single trial (warmup and one keystroke, each after the
                            window thread went quiet, without the 200) over preview-1000.md, 1000
                            Markdown lines that rotate a heading, a paragraph and a list item
                            (checked by SHA-256), after Ctrl+Shift+M opened the preview in the
                            other pane; the product marks no milestone for the preview, so the
                            trial waits for the window thread to go quiet after the chord and
                            again after the preview's tick before the warmup

One more optional bench records the C++ colouring (#816, ADR 0156 decision 15) the same way: it
runs only when --bench names it and is never compared with the reference or adopted into it:

  key-to-frame-single-cpp   the key-to-frame-single-long-line trial over single-cpp-1000.cpp,
                            1000 C++ lines of 100-120 code points that rotate five shapes (comment,
                            type, function, string, number, operators; checked by SHA-256), so
                            every frame lexes its visible lines and the 200 lines above them

Three more optional benches measure the editor with a language server on (#995 L1d, ADR 0161
decision 7, D60): they run only when --bench names them, are recorded with --record only, are
never compared with the eight and have no reference until hide adopts one after the L1 trial. Each
writes settings.v8 with lsp=on and lsp.cpp.command naming nib_fake_language_server.exe of the
same build folder as --executable into its own profile (out/speed/profile-lsp), opens
single-cpp-1000.cpp, and waits until that server runs as the editor's child and the window thread
went quiet (initialize is answered at once by the fake, and didOpen follows it), before the warmup:

  lsp-single-key            key-to-frame-single over that document with the fake --silent server
  lsp-burst-200             key-to-frame-burst-200 in the same trial (the same 50 ms arrival span)
  lsp-diagnostics-ready     reference value: the fake --diagnostics 100 answers didOpen and every
                            didChange with 100 diagnostics at once; the warmup and the measured
                            keystroke are each sent after the window thread went quiet, and the
                            value is the measured keystroke's input_received -> the second
                            frame_presented after it. The product marks no milestone for
                            diagnostics, so "the second frame" approximates "the frame that
                            carries the underlines" (publishDiagnostics -> WorkCompleted ->
                            repaint); a trial with fewer than two frames after it, or whose second
                            frame comes more than LSP_READY_GAP_MS after the first (the keystroke
                            and the underlines shared one frame, and the second is unrelated), is
                            missing; each trial's two frames are kept in the record

One more optional bench records matchparen (#999, ADR 0164 decision 5) the same way: it runs only
when --bench names it and is never compared with the reference or adopted into it:

  matchparen-single-key     the key-to-frame-single-long-line trial over matchparen-1000.cpp,
                            1000 C++ lines in blocks of 25 that open with `{` and close with `}`
                            around 23 lines full of `( ) [ ] { }` (checked by SHA-256); the
                            document starts with `{`, so every typed character leaves the caret
                            on that brace and every frame searches its partner 24 lines below

Two more optional benches record the minimap (#1017, ADR 0171 decision 6) the same way: they run
only when --bench names them and are never compared with the reference or adopted into it:

  minimap-single-key        the key-to-frame-single-cpp trial over single-cpp-1000.cpp with
                            settings.v8 features=minimap written into its own profile
                            (out/speed/profile-minimap), so every frame copies the held minimap
                            bitmap once and redraws the band of the typed row
  minimap-burst-200         the key-to-frame-burst-200 trial over the same document and profile:
                            200 keystrokes posted together, repeated and recorded missing the way
                            key-to-frame-burst-200 is (Issue #30 / #36)

One more optional bench records the indent guides (#1975, ADR 0193 decision 6) the same way:

  indentguides-single-key   the key-to-frame-single-cpp trial over single-cpp-1000.cpp with
                            settings.v8 features=indentguides written into its own profile
                            (out/speed/profile-indentguides), so every frame counts the indent of
                            the visible lines and draws the guides under the text

One more optional bench records the invisible characters (#1977, ADR 0193 decision 6) the same way:

  list-single-key           the key-to-frame-single-cpp trial over single-cpp-1000.cpp with
                            settings.v8 features=list written into its own profile
                            (out/speed/profile-list), so every frame walks the visible lines for
                            spaces, Tabs and line breaks and draws their marks over the text

One more optional bench records the bracket colors (#2093, ADR 0193 decisions 6 and 11) the same way:

  bracketcolors-single-key  the matchparen-single-key trial over matchparen-1000.cpp (the C++
                            document full of `( ) [ ] { }`, checked by SHA-256) with settings.v8
                            features=bracketcolors written into its own profile
                            (out/speed/profile-bracketcolors), so every frame counts the bracket
                            depth of the visible lines and cuts the glyph runs at each bracket;
                            the A/B against matchparen-single-key is the increment of the colors

Two more optional benches record the ghost text of the completion face (#2137, ADR 0200, D131)
the same way: they run only when --bench names them and are never compared with the reference or
adopted into it. Both open single-cpp-1000.cpp with lsp=on and the fake server answering every
textDocument/completion with --completion 100 (labels fake0 ... fake99) in their own profiles, wait
for the server as the lsp- benches do, press Ctrl+End (the ghost shows at the line end only), type
the trigger `.` and wait until the window thread went quiet (the answer arrived and the face is
open), then send the warmup `f` and the measured `a`, each after the window thread went quiet; both
characters are the heads of every candidate, so the face stays open and the ghost keeps showing.
No milestone tells whether the face is open, so each trial keeps a picture of the window taken
before the measured keystroke (outside its span) for review, as the palette bench does:

  completion-face-single-key
                            that trial with features=no_ghosttext (the face alone)
  completion-ghost-single-key
                            that trial with features=ghosttext; the A/B against
                            completion-face-single-key is the increment of the ghost text

Two more optional benches measure the word-start completion (#2257, ADR 0200 decisions 7 and 10)
under the lsp-single-key conditions (the C++ document, the fake --silent server that answers a
completion request with null, recorded only and never compared with the eight). Each writes its own
profile, presses Ctrl+End, and sends `w` (a word start: with the switch on it asks once and the null
answer closes the face), the warmup space and the measured `a` (the next word start), each after the
window thread went quiet:

  lsp-quick-suggest-off-key that trial with features=no_quicksuggest (no request)
  lsp-quick-suggest-key     that trial with features=quicksuggest; the A/B against
                            lsp-quick-suggest-off-key is the increment of the word-start request

Five more optional benches measure split (ADR 0120 decisions 2-7, ADR 0148 decision 14) and are
never compared with the reference: split-single-key-100 (S, one pane) and
split-pane-key-100-{same,other}-{vertical,horizontal} (P, two panes made with Ctrl+backslash or
Ctrl+Shift+backslash (VK_OEM_5) before the warmup; "other" puts an empty tab in the other pane with F6, Ctrl+T, F6).
A trial sends the warmup and then 100 characters, each after the window thread went quiet, and
keeps every keystroke's input_received -> next frame_presented; a trial short of 100 such values is
missing, and so is one whose split keys were not delivered or whose input count is not the split
keys' WM_KEYDOWN / WM_CHAR plus 101. --repetitions is the number of trials (1 by default for these), each summarised on its own
(median of the 50th/51st, nearest-rank p95, maximum, count over 16.7 ms). --split-document picks
the existing fixture (empty, large-16mib, long-line). --split-verdict S.json P.json reads two
records and prints one JSON verdict: unmeasurable when every trial of either record is missing
(with the reasons), incomparable unless body, exe SHA-256 and window size match, unmeasurable with
a missing trial, judged on the unrounded median and p95: pass when P - S <= max(1.0, 0.25 * S) and p95(P) <= 16.7,
fail otherwise; it exits 0 for pass only. Whether the panes really split is not observable from
the trial: the record keeps panesRequested, panesDelivered and the keys sent.

Both giant benches answer the grid question (ADR 0140 decision 2) that the editor puts up before it
lays out the body: --grid-answer yes (the default, ADR 0140 decision 8) opens the document as the grid,
--grid-answer no keeps it as text. A trial in which the question never comes up is missing.

--bench selects the stimulus to measure and the value to record, compare or adopt. Without it,
every bench runs. Related benches share their existing trial, but only the selected value is kept.
The palette trial saves a PNG of the candidate count before the measured character for review;
the PNG is evidence for a reviewer, not an automatic candidate-completion check.

--adopt writes the medians of every bench into this machine's reference; --adopt --bench <name>
writes that one key and leaves the other reference values and recordedAt untouched, which is how a
new bench joins a machine that already has references (ADR 0013 decision 3).

--record also writes and prints the startup breakdown of the two startup benches: the segment that
ends at each startup milestone, plus the "origin" segment (process creation -> the timing adapter's
bind, which the loader, the CRT, CoInitializeEx and the arguments live in). The breakdown is
recorded and shown only; BENCHES and the reference values are untouched (Issue #19). The single
keystroke benches (key-to-frame-single and its -long-line / -cpp / -preview-open / -giant-line-16mib
variants) get a breakdown of the same form: the measured keystroke's input_received -> frame_built
(the frame was built) -> frame_drawn (EndDraw returned) -> frame_presented (Present returned), each
segment named after the milestone it ends at. An exe built before #844 leaves that breakdown empty.

The exe under measurement is the Release one (build-release/NeNeNib.exe). The Debug exe carries
ASan and UBSan (eng/targets.cmake instruments the Debug configuration only), and an instrumented
run is not the speed of the product that ADR 0006 gates. eng/verify-window.py keeps driving the
Debug exe, because running the sanitizers against the real window is the point there.

A trial whose stimulus did not reach the window as specified is not a value: the 200 keystrokes
are repeated BURST_ATTEMPTS times and, when none of them arrives complete and together, that trial
of key-to-frame-burst-200 is recorded as missing instead (Issue #30). A trial that could not be
observed at all -- the unsaved confirmation never came up, or the editor left no finished
measurement file -- is the same kind of thing and joins the same repetition through
TrialNotObserved, instead of ending the run with a traceback the gate reads as a regression
(Issue #36). "values" carries the count in "missing", the median comes from the valid trials alone,
and a bench with fewer than MIN_VALID_SAMPLES of them is not judged at all. --check then leaves
with 1 for a regression and with 2 for a bench that could not be measured, which are different
things and say so in different words; eng/check.ps1 fails on both.

Each selected bench runs five times; the median and spread are recorded with it. References
live in eng/perf-reference.json per machine fingerprint (CPU name, display adapter, system DPI),
because the same numbers on another machine mean nothing (ADR 0006); the shared CI runners are
several hosts whose CPU generations differ by more than the tolerance, so they get one entry per
fingerprint as well (ADR 0016). A machine without a reference records valid numbers and passes, and
says in one line which host was not judged rather than passing in silence; so does a machine that
cannot put a window on a desktop. Widening a reference is an ADR decision, not a repair.

--pair BASE CANDIDATE (#2276) measures the benches named with --bench (one or several) with two
executables in turn, base candidate candidate base (A B B A) per round, --rounds times (2), each leg
--repetitions trials (5). It writes out/speed/pair-<time>.json with every leg's values and prints,
per bench, the medians of A and B, the difference and its percentage, each round's difference and
whether the rounds' signs agree. It never says whether that difference is a regression: no line,
no reference and no tolerance is involved (QLT-014's --check is untouched), and its exit code is 0
or 2, never 1. While each leg runs, the build and test processes (the PROCS of the 2026-12-11
gate58.sh) are counted every PAIR_SAMPLE_SECONDS; a round in which any sample found one is marked
invalid without looking at its values, and any invalid round, or a leg that delivered no value of a
bench, makes the exit code 2. Measuring again is the caller's decision.

Python standard library and ctypes only.
"""

from __future__ import annotations

import argparse
import csv
import ctypes as c
from ctypes import wintypes as w
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import threading
import time
import winreg

from window_driver import (answer_question, api, become_dpi_aware, capture_png, child_names, close,
                           covered_by, dismiss_dialog, IDNO, kernel, post_together, press_chord,
                           press_combination, raise_window, rectangle, start, stop,
                           take_foreground, user, VK_CONTROL, VK_SHIFT, VK_T, window_title,
                           WindowCovered, WindowUnavailable, write_settings, write_text)

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / "eng/perf-reference.json"
# 製品の速さを測るので、サニタイザの掛かっていない Release の exe を使う（ADR 0006 / 0011）。
RELEASE_EXECUTABLE = "build-release/NeNeNib.exe"
OUTPUT = ROOT / "out/speed"
REPETITIONS = 5
SETTLE_SECONDS = 0.6
SINGLE_KEY_SECONDS = 0.3
WARMUP_SECONDS = 0.5
BURST_KEYS = 200
BURST_SECONDS = 4.0
# 200 打鍵が「まとめて」届いたと言える幅。これを越えた試行は刺激が仕様どおりでないので測り直す。
# 空の文書の burst だけに当てる。16 MiB の本文では到着の幅が鍵の処理時間そのものになる（#179）。
BURST_SPAN_LIMIT_MS = 50.0
BURST_ATTEMPTS = 3
# 5 試行のうちこれだけ有効な値が無いベンチは「遅くなった」ではなく「測れなかった」（Issue #30）。
MIN_VALID_SAMPLES = 3
EXIT_SECONDS = 15.0
LARGE_LINES = 200_000
LARGE_LINE_BYTES = 84
LARGE_SECONDS = 60.0
PALETTE_FILES = 5000
PALETTE_WAIT_SECONDS = 1.5
# #291 の長い日本語行の文書を 1 バイトも違えずに作る（#298）。行は「6 桁の番号と空白」と同じ短文の
# 90 回の連結で、1 行 6217 bytes（2077 code points）＋ CRLF・1000 行・BOM なし・6,219,000 bytes。
LONG_LINE_SENTENCE = "日本語の長い行と分割表示の文字組みを測定する。"
LONG_LINE_REPEATS = 90
LONG_LINE_LINES = 1000
LONG_LINE_SHA256 = "ef2d1511a696984dcd4184498a852d944a8ca366bf847f440d1e46b73b32a6c5"
# 1 行が 16 MiB の文書（ADR 0138 決定 1）。ASCII だけ・改行なし・16,800,000 bytes ちょうどで、
# minified JSON 風の鍵と値を並べ、最後の鍵の値で長さを合わせて "}" で閉じる。
GIANT_LINE_BYTES = 16_800_000
GIANT_LINE_VALUE = "nenenib giant line sample value"
GIANT_LINE_SHA256 = "7888e16561252aa844dff7e65d9b9a6bfa6f64cd1324cdba255499144b0d211a"
# プレビューを開いた 1 打鍵の文書（#818）。long_line_document と同じ規則で、行は「印・6 桁の番号と
# 空白・同じ短文の 86 回の連結」・CRLF・1000 行・BOM なし。印は見出し / 段落 / リスト項目を行ごとに
# 回し（`# ` / なし / `- `）、どれも巨大な行のしきい値 16,384 の下（1 行 2,000 code points 前後）。
# 番号を印の後に置くのは、行頭が番号だと見出しとリストにならないため。
PREVIEW_MARKS = ("# ", "", "- ")
PREVIEW_REPEATS = 86
PREVIEW_LINES = 1000
PREVIEW_SHA256 = "5878ba0b9dff061ce45b27cc92d8775277cc2fde4316cf981b11668232bbf3cf"
# 構文の色分けの 1 打鍵の文書（#816）。long_line_document と同じく決定的に作り、SHA-256 で守る。
# 5 つの C++ らしい行（コメント・型・関数・文字列・数字・演算子）を番号つきで回す。1 行は 100〜120
# code points・CRLF・1000 行・BOM なし。拡張子が .cpp なので文書の言語は cpp（ADR 0154）。
CPP_TEMPLATES = (
    r"    constexpr std::size_t limit_{n} = 0x{h}U; // 構文の色分けのベンチの行で、定数の初期化と日本語の注記を同じ一行に並べて字句器の費用を測る。",
    r"    [[nodiscard]] bool inside_{n}(const Point &point, unsigned count) noexcept {{ return count > 0; }}",
    r'    const char *name_{n} = "nib sample {n} with an \"escaped\" quote, a tab \t and a new line \n";',
    r"    /* ブロック {n} */ if (point.x < 0 || point.y >= limit_{n}) {{ return false; }} // 範囲の外は偽を返し、内は次の行へ進む",
    r"    for (int index = 0; index < {d}; ++index /* 回数 */) {{ total_{n} += static_cast<double>(index) * 1.5e-3; }}",
)
CPP_LINES = 1000
CPP_SHA256 = "4e8e2597f1f9c351ac4ace227fe3fb346ba1f6bd1c4b8d072a057c258032367d"
# matchparen の 1 打鍵（#999・ADR 0164 の決定 5）。25 行の塊が `{` で始まり `}` で終わり、間の 23 行は
# 括弧の多い呼び出し。CRLF・1000 行・BOM なし・拡張子が .cpp なので構文の区間も付く。
MATCHPAREN_BLOCK = 25
MATCHPAREN_LINE = "    call_{n}(values[{k}], {{ {k}, ({k} + 1) }}, other(x[0]));"
MATCHPAREN_LINES = 1000
MATCHPAREN_SHA256 = "c7a84cc9a183babe4ea1ae1b58c0b6def4212930730662a64881cb2ac87870c9"
# 512 MiB と 1 GiB の文書（ADR 0159 の決定 10）。1 行は「8 桁の番号と空白」と固定の文で 62 bytes ＋
# CRLF の 64 bytes・BOM なし・大きさちょうど。決定的に作り、SHA-256 で守る。
LARGE_FILE_LINE = "nenenib large file sample line for the 512 MiB / 1 GiB open bench"
LARGE_FILE_LINE_BYTES = 64
LARGE_FILE_SHA256 = {
    "open-large-file-512mib": "20a4524b5234f3aa8230fb9f6bdaef23e01db64cb19e5f4074d499722dfd5f6f",
    "open-large-file-1gib": "eabf15326af763b1ffe23c81b6d44996e96aa0ebb90f97a14c711db7effd6ae2",
}
# 1 GiB の裏の読みと改行の索引は秒の桁になり得る。揃わなければその試行は欠測。
LARGE_FILE_SECONDS = 180.0
TITLE_POLL_SECONDS = 0.01
# プレビューの解析は worker が裏で行い、ui の tick が結果を引く（ADR 0155）。鍵の後に窓のスレッドが
# 静かになってからさらにこれだけ待ち、もう一度静かになるのを待つ。
PREVIEW_TICK_SECONDS = 0.5
VK_M = 0x4D
# 巨大な行の 1 打鍵は秒の桁になり得るので、固定の待ちではなく窓のスレッドが静かになるのを待つ。
# 窓のスレッドの CPU 時間が QUIET_SECONDS の間に QUIET_CPU_MS しか進まなければ、描き終えたとみなす。
QUIET_SECONDS = 0.5
QUIET_CPU_MS = 20.0
QUIET_POLL_SECONDS = 0.05
THREAD_QUERY_LIMITED_INFORMATION = 0x0800
FILE_TIME_TICKS_PER_MILLISECOND = 10_000
MICROSECONDS_PER_MILLISECOND = 1000.0
DISPLAY_ADAPTERS = r"SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\0000"
CENTRAL_PROCESSOR = r"HARDWARE\DESCRIPTION\System\CentralProcessor\0"
BENCHES = ("startup-first-frame", "startup-window-shown", "key-to-frame-single",
           "key-to-frame-burst-200", "open-large-file-16mib", "key-to-frame-burst-200-16mib",
           "key-to-frame-palette-5000", "key-to-frame-single-long-line")
# --bench で名指ししたときだけ測る 2 本（ADR 0138 決定 4）。compare() は BENCHES だけを見る。
GIANT_OPEN_BENCH = "open-giant-line-16mib"
GIANT_SINGLE_BENCH = "key-to-frame-single-giant-line-16mib"
# split の S / P（ADR 0120 決定 2〜7・ADR 0148 決定 14）。1 打鍵ずつ次の提示を待つ 100 打鍵で、
# 基準値とは比べず --split-verdict が S と P の記録の対を判定する。compare() は見ない。
SPLIT_SINGLE_BENCH = "split-single-key-100"
SPLIT_PANE_BENCHES = {"split-pane-key-100-same-vertical": ("vertical", False),
                      "split-pane-key-100-same-horizontal": ("horizontal", False),
                      "split-pane-key-100-other-vertical": ("vertical", True),
                      "split-pane-key-100-other-horizontal": ("horizontal", True)}
SPLIT_BENCHES = (SPLIT_SINGLE_BENCH, *SPLIT_PANE_BENCHES)
GIANT_BENCHES = (GIANT_OPEN_BENCH, GIANT_SINGLE_BENCH)
# 512 MiB と 1 GiB の文書を開く（ADR 0159 の決定 10・段 6・D63）。--bench で名指ししたときだけ測り、
# 基準値に載せない。値はプロセスの生成から、裏の読みが揃って窓の題名がその文書の名前になるまで。
LARGE_FILE_BENCHES = {"open-large-file-512mib": 512 * 1024 * 1024,
                      "open-large-file-1gib": 1024 * 1024 * 1024}
# プレビューを開いた 1 打鍵（#818）。--bench で名指ししたときだけ測り、基準値に載せない。
PREVIEW_BENCH = "key-to-frame-single-preview-open"
# C++ の文書の 1 打鍵（#816・ADR 0156 の決定 15）。--bench で名指ししたときだけ測り、基準値に載せない。
CPP_BENCH = "key-to-frame-single-cpp"
# LSP オンの 3 本（#995 L1d・ADR 0161 の決定 7・D60）。--bench で名指ししたときだけ測り、オフの 8 本と
# 比べず、基準値は L1 の試用の後に hide が採る（それまで --record だけ）。
LSP_SINGLE_BENCH = "lsp-single-key"
LSP_BURST_BENCH = "lsp-burst-200"
LSP_READY_BENCH = "lsp-diagnostics-ready"
LSP_BENCHES = (LSP_SINGLE_BENCH, LSP_BURST_BENCH, LSP_READY_BENCH)
# 括弧の上のキャレットの 1 打鍵（#999・ADR 0164 の決定 5）。--bench で名指ししたときだけ測り、
# 基準値に載せない（+1% の線は設計席が空の文書の 1 打鍵の A/B で見る）。
MATCHPAREN_BENCH = "matchparen-single-key"
# ミニマップをオンにした C++ の文書の 1 打鍵（#1017・ADR 0171 の決定 6）。--bench で名指ししたときだけ
# 測り、基準値に載せない（+1% の線は設計席がオフの空の文書の 1 打鍵の A/B で見る）。
MINIMAP_BENCH = "minimap-single-key"
# 同じ文書と profile の 200 打鍵（#1017・ADR 0171 の決定 6）。同じく --bench で名指ししたときだけ。
MINIMAP_BURST_BENCH = "minimap-burst-200"
# 道具の profile を分ける。features=minimap の settings.v8 がほかのベンチの profile に残らないように。
MINIMAP_PROFILE = "profile-minimap"
# インデントガイドをオンにした C++ の文書の 1 打鍵（#1975・ADR 0193 の決定 6）。--bench で名指ししたとき
# だけ測り、基準値に載せない（オンの費用は別の基準・D60 と同じ考え）。
INDENT_GUIDES_BENCH = "indentguides-single-key"
# 道具の profile を分ける。features=indentguides の settings.v8 がほかのベンチの profile に残らないように。
INDENT_GUIDES_PROFILE = "profile-indentguides"
# 不可視文字をオンにした C++ の文書の 1 打鍵（#1977・ADR 0193 の決定 6）。--bench で名指ししたときだけ
# 測り、基準値に載せない（オンの費用は別の基準・D60 と同じ考え）。
LIST_BENCH = "list-single-key"
# 道具の profile を分ける。features=list の settings.v8 がほかのベンチの profile に残らないように。
LIST_PROFILE = "profile-list"
# 括弧の色分けをオンにした括弧の多い C++ の文書の 1 打鍵（#2093・ADR 0193 の決定 6・11）。--bench で
# 名指ししたときだけ測り、基準値に載せない（オンの費用は別の基準・D60 と同じ考え）。文書と試行は
# matchparen-single-key と同じで、その差が色分けの増分。
BRACKET_COLORS_BENCH = "bracketcolors-single-key"
# 道具の profile を分ける。features=bracketcolors の settings.v8 がほかのベンチの profile に残らないように。
BRACKET_COLORS_PROFILE = "profile-bracketcolors"
# 補完の面のゴーストテキストの A/B（#2137・ADR 0200・D131）。--bench で名指ししたときだけ測り、基準値に
# 載せない（オンの費用は別の基準・D60 と同じ考え）。試行は同じで、違うのは features= に ghosttext が
# 在るかだけ。completion-face-single-key との差がゴーストの増分。
COMPLETION_FACE_BENCH = "completion-face-single-key"
COMPLETION_GHOST_BENCH = "completion-ghost-single-key"
COMPLETION_BENCHES = (COMPLETION_FACE_BENCH, COMPLETION_GHOST_BENCH)
# 道具の profile を分ける（ベンチごと）。lsp=on と features=ghosttext がほかの profile に残らないように。
COMPLETION_PROFILES = {COMPLETION_FACE_BENCH: "profile-completion-face",
                       COMPLETION_GHOST_BENCH: "profile-completion-ghost"}
# face の側も no_ghosttext をはっきり書く（ghosttext の既定が変わっても A/B が崩れない・#2184 のレビュー 3）。
COMPLETION_FEATURES = {COMPLETION_FACE_BENCH: "no_ghosttext", COMPLETION_GHOST_BENCH: "ghosttext"}
# 替え玉の --completion の件数（label は fake0 … fake99）。補完のベンチの既存の値が無いので 100。
COMPLETION_ITEMS = 100
COMPLETION_ARGUMENT = f"--completion {COMPLETION_ITEMS}"
# 合図の字（替え玉の triggerCharacters）と、ならしと測る字（どの候補の頭の字でもあり、打った後も
# 面が閉じずにゴーストが出続ける）。
COMPLETION_TRIGGER = "."
COMPLETION_WARMUP = "f"
COMPLETION_MEASURED = "a"
# 名前の打ち始めで開く面の A/B（#2257・ADR 0200 の決定 7・10）。--bench で名指ししたときだけ測り、基準値に
# 載せない（オンの費用は別の基準・D60 と同じ考え）。替え玉は lsp-single-key と同じ --silent（補完の要求に
# null で答える）で、違うのは features= に quicksuggest が在るかだけ。off との差が語の頭の要求の増分。
QUICK_SUGGEST_OFF_BENCH = "lsp-quick-suggest-off-key"
QUICK_SUGGEST_BENCH = "lsp-quick-suggest-key"
QUICK_SUGGEST_BENCHES = (QUICK_SUGGEST_OFF_BENCH, QUICK_SUGGEST_BENCH)
QUICK_SUGGEST_PROFILES = {QUICK_SUGGEST_OFF_BENCH: "profile-quick-suggest-off",
                          QUICK_SUGGEST_BENCH: "profile-quick-suggest"}
QUICK_SUGGEST_FEATURES = {QUICK_SUGGEST_OFF_BENCH: "no_quicksuggest",
                          QUICK_SUGGEST_BENCH: "quicksuggest"}
# 先の語の頭（オンなら 1 通頼み、null の答えで面が閉じる）・ならしの空白・測る語の頭。
QUICK_SUGGEST_KEYS = (("w", "the first word start"), (" ", "the warmup keystroke"),
                      ("a", "the measured keystroke"))
VK_END = 0x23
OPTIONAL_BENCHES = (*GIANT_BENCHES, *SPLIT_BENCHES, PREVIEW_BENCH, CPP_BENCH,
                    *LARGE_FILE_BENCHES, *LSP_BENCHES, MATCHPAREN_BENCH, MINIMAP_BENCH,
                    MINIMAP_BURST_BENCH, INDENT_GUIDES_BENCH, LIST_BENCH, BRACKET_COLORS_BENCH,
                    *COMPLETION_BENCHES, *QUICK_SUGGEST_BENCHES)
# 替え玉のサーバーは測る exe と同じ build の中のもの（tests/adapters/FakeLanguageServerMain.cpp）。
LSP_SERVER = "nib_fake_language_server.exe"
LSP_DIAGNOSTICS = 100
# 替え玉に渡す引数（ベンチごと・記録の languageServer.arguments もここから書く・#2184 のレビュー 3）。
LSP_KEYS_ARGUMENT = "--silent"
LSP_READY_ARGUMENT = f"--diagnostics {LSP_DIAGNOSTICS}"
# 打鍵の frame と診断の frame の間隔の上限（#1217 のレビュー R3-1）。替え玉はマイクロ秒で答え、席の
# 確認では診断の frame は打鍵の frame の約 1 ms 後、無関係な frame（閉じる・タイマー）は 300 ms 以上後
# だった。これを越えた 2 枚目は打鍵と下線が 1 枚に重なった試行の別の frame なので欠測にする。
LSP_READY_GAP_MS = 100.0
# lsp-diagnostics-ready の試行ごとの [1 枚目, 2 枚目]（打鍵の input_received からの ms）。記録に残す。
LSP_READY_FRAMES: list = []
# 道具の profile を分ける。lsp=on の settings.v8 がオフのベンチの profile に残らないように。
LSP_PROFILE = "profile-lsp"
PACED_KEYS = 100
PACED_CHARACTER = "a"
PACED_BUDGET_MS = 16.7
SPLIT_MEDIAN_FLOOR_MS = 1.0
SPLIT_MEDIAN_RATIO = 0.25
# 本文の選び方は既存の fixture の 3 つだけ（新しい fixture は作らない）。
SPLIT_DOCUMENTS = ("empty", "large-16mib", "long-line")
VK_F6 = 0x75
# JIS の ¥ / US の \ の鍵。Ctrl+\ が左右、Ctrl+Shift+\ が上下（ADR 0148 決定 14）。
VK_OEM_5 = 0xDC
# ToUnicodeEx の flag: 鍵盤の状態（dead key）を変えずに問う（Windows 10 1607 以降）。
TO_UNICODE_KEEP_STATE = 0x4
SPLIT_KEYS_NOT_DELIVERED = "split keys not delivered"
PALETTE_BENCH = "key-to-frame-palette-5000"
# 長い行の 1 打鍵は key-to-frame-single と同じ試行（keys_trial）で、違うのは開く文書だけ（#298）。
LONG_LINE_BENCH = "key-to-frame-single-long-line"
# 打鍵のベンチは 1 本の試行の経路を共有し、開く本文だけが違う（ADR 0044 決定 6）。
# 16 MiB の試行の 1 打鍵は暖機と同じ扱いで、値にするのは 200 打鍵だけ。
EMPTY_BURST_BENCH = "key-to-frame-burst-200"
LARGE_BURST_BENCH = "key-to-frame-burst-200-16mib"
# 16 MiB の試行の到着の幅は欠測の理由にしない代わりに、内訳と同じ形で記録に残す（#179）。
ARRIVAL_SEGMENT = "keysArrivalSpan"
# 起動の節目の正典順（Issue #19 / core::Milestone と同じ綴り）。区間名は「到達する節目の名前」で、
# 最初の区間 "origin" だけはプロセス生成 -> bind（loader・CRT・COM・引数）を指す。
# 末尾の body_presented は本文を描いた最初の frame（#546）。問いの無い文書では frame_presented と
# 同じ frame なので区間はほぼ 0、巨大な行では答えの後の本文の frame までの区間になる。
ORIGIN_SEGMENT = "origin"
BODY_MILESTONE = "body_presented"
STARTUP_MILESTONES = ("document_opened", "window_created", "backdrop_applied", "window_shown",
                      "device_created", "swap_chain_created", "composition_bound",
                      "context_created", "text_formats_created", "frame_presented",
                      BODY_MILESTONE)
# 表示形式の問いの MessageBoxW の前後（#689）。この間は計測器が答えるまでの待ちで、製品の速さ
# ではないので開くの値から引き、内訳には QUESTION_WAIT_SEGMENT として別に載せる。
QUESTION_SHOWN = "question_shown"
QUESTION_ANSWERED = "question_answered"
QUESTION_WAIT_SEGMENT = "questionWait"
# 活性化せずに見せた窓を最初の frame の後に前へ出し終えた節目（ADR 0013 の追補 2026-12-16・#895）。
# 起動の正典順の外で、frame_presented -> window_activated を内訳に別に載せる（値には入らない）。
# 前に出さなかった起動と、この節目より前の exe では載らない。
ACTIVATED_MILESTONE = "window_activated"
ACTIVATION_SEGMENT = "activationAfterFirstFrame"
# 内訳を出すのは起動のベンチだけ。打鍵のベンチは起動の節目を測る刺激ではない。
STARTUP_BENCHES = ("startup-first-frame", "open-large-file-16mib", GIANT_OPEN_BENCH)
# 単打の段（#844）。input_received -> frame_built（frame を作り終えた）-> frame_drawn（EndDraw が
# 返った）-> frame_presented（Present が返った）。区間名は起動の内訳と同じく「到達する節目の名前」。
KEY_MILESTONES = ("frame_built", "frame_drawn", "frame_presented")
SINGLE_BENCHES = ("key-to-frame-single", LONG_LINE_BENCH, CPP_BENCH, PREVIEW_BENCH,
                  GIANT_SINGLE_BENCH, LSP_SINGLE_BENCH, MATCHPAREN_BENCH, MINIMAP_BENCH,
                  INDENT_GUIDES_BENCH, LIST_BENCH, BRACKET_COLORS_BENCH, *COMPLETION_BENCHES,
                  *QUICK_SUGGEST_BENCHES)
# 記録の breakdown には 16 MiB の打鍵の到着の幅（ARRIVAL_SEGMENT）も同じ形で載せる（#179）。
BREAKDOWN_BENCHES = (*STARTUP_BENCHES, LARGE_BURST_BENCH, *SINGLE_BENCHES, *LARGE_FILE_BENCHES)


# --pair（#2276）: 2 つの exe を巡ごとに A B B A の順で測り、差だけを出す（合否・線・許容は無い）。
PAIR_ROUNDS = 2
PAIR_ORDER = ("base", "candidate", "candidate", "base")
PAIR_SAMPLE_SECONDS = 5.0
# 測る間に 1 度でも居たら、その巡を無効にするビルドと試験の process。2026-12-11 の
# D:/NeNeNib/scripts/20261211/gate58.sh の PROCS と同じ並び（tasklist の行を大小を問わず探す）。
BUILD_PROCESSES = re.compile(r"clang-tidy|clang-cl|ninja|cmake|nib_tests|nib_vim_replay"
                             r"|nib_window_tests|nib_coverage|lld-link|ctest|msbuild|cl\.exe"
                             r"|link\.exe|llvm-cov|llvm-profdata", re.IGNORECASE)


class TrialNotObserved(RuntimeError):
    """One trial of the keystroke bench was not observed; the caller repeats it or records missing.

    WindowUnavailable means this machine could not put a window on a desktop, which the gate records
    and passes (ADR 0011 decision 4). A trial whose unsaved confirmation never came up, or whose
    measurement file is absent or unfinished, says nothing about the machine, so it never borrows
    that meaning: it is one trial that delivered no observation (Issue #36).
    """


def registry_text(key: str, name: str, fallback: str) -> str:
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, key) as handle:
            value, _ = winreg.QueryValueEx(handle, name)
    except OSError:
        return fallback
    return str(value).strip()


def machine() -> dict:
    """CPU name, display adapter and system DPI; the exe never reports its own environment."""
    cpu = registry_text(CENTRAL_PROCESSOR, "ProcessorNameString", "unknown processor")
    gpu = registry_text(DISPLAY_ADAPTERS, "DriverDesc", "unknown display adapter")
    dpi = int(user.GetDpiForSystem())
    digest = hashlib.sha256("|".join([cpu, gpu, str(dpi)]).encode("utf-8")).hexdigest()[:16]
    return {"fingerprint": digest, "cpu": cpu, "gpu": gpu, "dpi": dpi}


def stamp() -> str:
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H-%M-%SZ")


def prepare(build: Path) -> tuple[Path, dict, Path]:
    """A private copy of the exe, an isolated profile, and the folder the reports go into."""
    OUTPUT.mkdir(parents=True, exist_ok=True)
    executable = OUTPUT / "NeNeNib.exe"
    shutil.copy2(build, executable)
    profile = OUTPUT / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    environment = dict(os.environ, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    return executable, environment, OUTPUT


def large_document(folder: Path) -> Path:
    """200,000 CRLF lines of fixed ASCII, rebuilt only when it is missing or the wrong size."""
    path = folder / "large.txt"
    expected = LARGE_LINES * LARGE_LINE_BYTES
    if path.is_file() and path.stat().st_size == expected:
        return path
    filler = "nenenib speed sample line for the open-large-file bench "
    with path.open("w", encoding="utf-8", newline="") as handle:
        for index in range(LARGE_LINES):
            handle.write((f"{index:06d} " + filler + filler)[:LARGE_LINE_BYTES - 2] + "\r\n")
    return path


def palette_document(folder: Path) -> Path:
    """A document among 5000 fixture files; existing fixture files are left alone."""
    directory = folder / "palette-folder"
    directory.mkdir(parents=True, exist_ok=True)
    for index in range(PALETTE_FILES):
        path = directory / f"f{index:04d}.txt"
        if not path.is_file():
            path.write_text("nib\n", encoding="utf-8")
    return directory / "f0000.txt"


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def long_line_document(folder: Path) -> Path:
    """#291's long Japanese document byte for byte; any other digest stops before a trial (#298)."""
    path = folder / "long-japanese.txt"
    if path.is_file() and file_sha256(path) == LONG_LINE_SHA256:
        return path
    line = LONG_LINE_SENTENCE * LONG_LINE_REPEATS
    with path.open("w", encoding="utf-8", newline="") as handle:
        for index in range(LONG_LINE_LINES):
            handle.write(f"{index:06d} {line}\r\n")
    digest = file_sha256(path)
    if digest != LONG_LINE_SHA256:
        raise SystemExit(f"Speed: {path} has SHA-256 {digest}, not {LONG_LINE_SHA256};"
                         f" {LONG_LINE_BENCH} is not measured")
    return path


def giant_line_text() -> str:
    """One ASCII line of 16,800,000 bytes: minified-JSON-like pairs, the last value fills the rest.

    The line is "{" + n pairs of '"k000000":"<value>",' + a last pair whose value is cut to the
    length that is left + "}". Nothing in it is a newline, so the editor sees one line (ADR 0138).
    """
    pair = f'"k{0:06d}":"{GIANT_LINE_VALUE}",'
    last_overhead = len(f'"k{0:06d}":"') + len('"}')
    count = (GIANT_LINE_BYTES - 1 - last_overhead) // len(pair)
    filler = GIANT_LINE_BYTES - 1 - last_overhead - count * len(pair)
    pairs = "".join(f'"k{index:06d}":"{GIANT_LINE_VALUE}",' for index in range(count))
    last = f'"k{count:06d}":"' + (GIANT_LINE_VALUE * 2)[:filler] + '"}'
    return "{" + pairs + last


def giant_line_document(folder: Path) -> Path:
    """ADR 0138's one-line document byte for byte; any other digest stops before a trial."""
    path = folder / "giant-line.txt"
    if path.is_file() and file_sha256(path) == GIANT_LINE_SHA256:
        return path
    with path.open("w", encoding="ascii", newline="") as handle:
        handle.write(giant_line_text())
    digest = file_sha256(path)
    if digest != GIANT_LINE_SHA256:
        raise SystemExit(f"Speed: {path} has SHA-256 {digest}, not {GIANT_LINE_SHA256};"
                         f" {', '.join(GIANT_BENCHES)} are not measured")
    return path


def large_file_text_chunk(first: int, count: int) -> bytes:
    """count lines of the 512 MiB / 1 GiB document starting at line number first."""
    return "".join(f"{index:08d} {LARGE_FILE_LINE}"[:LARGE_FILE_LINE_BYTES - 2] + "\r\n"
                   for index in range(first, first + count)).encode("ascii")


def large_file_document(folder: Path, bench: str) -> Path:
    """ADR 0159's 512 MiB or 1 GiB document byte for byte; any other digest stops before a trial."""
    size = LARGE_FILE_BENCHES[bench]
    path = folder / f"{bench}.txt"
    if (path.is_file() and path.stat().st_size == size
            and file_sha256(path) == LARGE_FILE_SHA256[bench]):
        return path
    folder.mkdir(parents=True, exist_ok=True)
    lines = size // LARGE_FILE_LINE_BYTES
    step = 1 << 16
    with path.open("wb") as handle:
        for first in range(0, lines, step):
            handle.write(large_file_text_chunk(first, min(step, lines - first)))
    digest = file_sha256(path)
    if digest != LARGE_FILE_SHA256[bench]:
        raise SystemExit(f"Speed: {path} has SHA-256 {digest}, not {LARGE_FILE_SHA256[bench]};"
                         f" {bench} is not measured")
    return path


def preview_document(folder: Path) -> Path:
    """#818's 1000-line Markdown byte for byte; any other digest stops before a trial."""
    path = folder / "preview-1000.md"
    if path.is_file() and file_sha256(path) == PREVIEW_SHA256:
        return path
    sentence = LONG_LINE_SENTENCE * PREVIEW_REPEATS
    with path.open("w", encoding="utf-8", newline="") as handle:
        for index in range(PREVIEW_LINES):
            handle.write(f"{PREVIEW_MARKS[index % len(PREVIEW_MARKS)]}{index:06d} {sentence}\r\n")
    digest = file_sha256(path)
    if digest != PREVIEW_SHA256:
        raise SystemExit(f"Speed: {path} has SHA-256 {digest}, not {PREVIEW_SHA256};"
                         f" {PREVIEW_BENCH} is not measured")
    return path


def cpp_document(folder: Path) -> Path:
    """#816's 1000-line C++ document byte for byte; any other digest stops before a trial."""
    path = folder / "single-cpp-1000.cpp"
    if path.is_file() and file_sha256(path) == CPP_SHA256:
        return path
    with path.open("w", encoding="utf-8", newline="") as handle:
        for index in range(CPP_LINES):
            template = CPP_TEMPLATES[index % len(CPP_TEMPLATES)]
            line = template.format(n=f"{index:06d}", h=f"{index:05X}", d=index % 97 + 3)
            handle.write(f"{line}\r\n")
    digest = file_sha256(path)
    if digest != CPP_SHA256:
        raise SystemExit(f"Speed: {path} has SHA-256 {digest}, not {CPP_SHA256};"
                         f" {CPP_BENCH} is not measured")
    return path


def matchparen_text() -> str:
    """#999's 1000-line C++ document: blocks of 25 lines from `{` to `}` around bracket-heavy calls."""
    lines = []
    for index in range(MATCHPAREN_LINES):
        position = index % MATCHPAREN_BLOCK
        if position == 0:
            lines.append("{")
        elif position == MATCHPAREN_BLOCK - 1:
            lines.append("}")
        else:
            lines.append(MATCHPAREN_LINE.format(n=f"{index:06d}", k=position))
    return "".join(f"{line}\r\n" for line in lines)


def matchparen_document(folder: Path) -> Path:
    """#999's document byte for byte; any other digest stops before a trial."""
    path = folder / "matchparen-1000.cpp"
    if path.is_file() and file_sha256(path) == MATCHPAREN_SHA256:
        return path
    path.write_bytes(matchparen_text().encode("ascii"))
    digest = file_sha256(path)
    if digest != MATCHPAREN_SHA256:
        raise SystemExit(f"Speed: {path} has SHA-256 {digest}, not {MATCHPAREN_SHA256};"
                         f" {MATCHPAREN_BENCH} is not measured")
    return path


def report_path(folder: Path, name: str) -> Path:
    path = folder / f"marks-{name}.json"
    path.unlink(missing_ok=True)
    return path


def read_report(path: Path) -> dict:
    if not path.is_file():
        raise WindowUnavailable(f"the editor wrote no measurement file at {path}")
    return json.loads(path.read_text(encoding="utf-8"))


def marks_of(text: str) -> list | None:
    """A measurement file's marks, or None when the text is not a finished measurement file.

    The keystroke bench reads its file this way rather than through read_report, because a trial
    that ends in its own failure is killed by stop(), which leaves either nothing at all or a file
    that stops in the middle of an object. That is one unobserved trial, not a machine without a
    window, so it must not become WindowUnavailable (Issue #36).
    """
    try:
        report = json.loads(text)
    except json.JSONDecodeError:
        return None
    marks = report.get("marks") if isinstance(report, dict) else None
    return marks if isinstance(marks, list) else None


def observed_marks(path: Path) -> list:
    """The marks of a trial's measurement file; an absent or unfinished one ends the trial."""
    marks = marks_of(path.read_text(encoding="utf-8")) if path.is_file() else None
    if marks is None:
        raise TrialNotObserved(f"the editor left no finished measurement file ({path.name})")
    return marks


def first_reading(marks: list, milestone: str) -> int:
    """The first qpcMicroseconds of that milestone; device lost re-marks, so later ones are noise."""
    for entry in marks:
        if entry["milestone"] == milestone:
            return int(entry["qpcMicroseconds"])
    raise AssertionError(f"the measured exe never marked {milestone}"
                         " (an exe built before Issue #19?)")


def breakdown(report: dict) -> dict:
    """One run's startup segments in ms, in the canonical order, each ending at its milestone."""
    marks = report["marks"]
    segments = {ORIGIN_SEGMENT: float(report["processCreationToOriginMs"])}
    previous = 0
    for milestone in STARTUP_MILESTONES:
        reading = first_reading(marks, milestone)
        segments[milestone] = (reading - previous) / MICROSECONDS_PER_MILLISECOND
        previous = reading
    if any(entry["milestone"] == ACTIVATED_MILESTONE for entry in marks):
        segments[ACTIVATION_SEGMENT] = ((first_reading(marks, ACTIVATED_MILESTONE)
                                         - first_reading(marks, "frame_presented"))
                                        / MICROSECONDS_PER_MILLISECOND)
    return segments


def question_wait(marks: list) -> float | None:
    """question_shown -> question_answered in ms, or None for an exe without both marks (#689)."""
    names = {entry["milestone"] for entry in marks}
    if QUESTION_SHOWN not in names or QUESTION_ANSWERED not in names:
        return None
    return ((first_reading(marks, QUESTION_ANSWERED) - first_reading(marks, QUESTION_SHOWN))
            / MICROSECONDS_PER_MILLISECOND)


def frame_after(marks: list, index: int) -> int | None:
    """The first frame presented after that input, or None when the run ended before one was."""
    for entry in marks[index + 1:]:
        if entry["milestone"] == "frame_presented":
            return int(entry["qpcMicroseconds"])
    return None


def input_indexes(marks: list) -> list[int]:
    return [index for index, entry in enumerate(marks) if entry["milestone"] == "input_received"]


def key_segments(marks: list, index: int) -> dict:
    """That input's segments to the frame that answered it, in ms, or {} when they were not marked.

    The frame is the first frame_presented after the input; its frame_built and frame_drawn are the
    last ones between the two (a frame that failed and was built again starts over). An exe built
    before #844 marks neither, and its breakdown stays empty rather than invented (#844).
    """
    built, drawn, presented = KEY_MILESTONES
    readings: dict = {}
    for entry in marks[index + 1:]:
        milestone = entry["milestone"]
        if milestone == built:
            readings = {built: int(entry["qpcMicroseconds"])}
        elif milestone == drawn and built in readings:
            readings[drawn] = int(entry["qpcMicroseconds"])
        elif milestone == presented:
            if drawn not in readings:
                return {}
            readings[presented] = int(entry["qpcMicroseconds"])
            break
    if presented not in readings:
        return {}
    segments = {}
    previous = int(marks[index]["qpcMicroseconds"])
    for milestone in KEY_MILESTONES:
        segments[milestone] = (readings[milestone] - previous) / MICROSECONDS_PER_MILLISECOND
        previous = readings[milestone]
    return segments


def single_segments(marks: list, inputs: list) -> dict:
    """key_segments of inputs[1], the keystroke measured_single measures; {} without one."""
    if len(inputs) < 2:
        return {}
    return key_segments(marks, inputs[1])


def bench_startup(executable: Path, environment: dict, folder: Path) -> tuple[dict, dict]:
    report = report_path(folder, "startup")
    # 鍵を送らない起動のベンチは設定ファイル無しのまま測る（基準値の条件・設計席の裁定 2026-12-10）。
    process, window, _ = start(executable, environment, ["--measure", str(report)],
                               bare_profile=True)
    try:
        close(window)
        process.wait(timeout=EXIT_SECONDS)
    finally:
        stop(process)
    measured = read_report(report)
    # 窓が見えるまで（ADR 0013 の決定 3）。原点までの区間に window_shown の読みを足す。
    shown = (float(measured["processCreationToOriginMs"])
             + first_reading(measured["marks"], "window_shown") / MICROSECONDS_PER_MILLISECOND)
    return ({"startup-first-frame": float(measured["processCreationToFirstFrameMs"]),
             "startup-window-shown": shown},
            {"startup-first-frame": breakdown(measured)})


def bench_keys(executable: Path, environment: dict, folder: Path,
               document: Path | None = None) -> tuple[dict, dict]:
    """One keystroke, then 200 posted at once: Windows holds WM_PAINT until the queue drains.

    With a document the same trial runs after that document was opened by the startup argument,
    and only its burst becomes a value, as key-to-frame-burst-200-16mib (ADR 0044 decision 6).

    A trial only measures coalescing if the 200 messages really were in the queue together. When
    the posting process is starved the editor reads them as they arrive and the number becomes the
    poster's speed, which shows up as a burst whose inputs span hundreds of milliseconds; a window
    that is covered or starved can end up measuring fewer of them than were posted. Both are a
    stimulus that was not delivered as specified, so the trial is repeated rather than recorded,
    and when BURST_ATTEMPTS of them fail in a row the burst of that trial is missing rather than a
    value (Issue #30). Over the 16 MiB document the span is the editor's own reading time, so
    only the count and the frame decide there and the span is recorded (Issue #179). The single
    keystroke is a stimulus of its own: it stays a value whenever that keystroke and the frame
    that answered it were measured.

    A trial can also deliver no observation at all (TrialNotObserved), and that is repeated in the
    same place and for the same reason; a trial that ended there measured neither keystroke, so its
    single is None too and the record says "missing" rather than carrying an older trial's number
    (Issue #36).
    """
    name = EMPTY_BURST_BENCH if document is None else LARGE_BURST_BENCH
    single = None
    for attempt in range(BURST_ATTEMPTS):
        try:
            single, burst, span, delivered, steps = keys_trial(executable, environment, folder,
                                                               document)
        except TrialNotObserved as unobserved:
            single, reason = None, str(unobserved)
        else:
            reason = burst_failure(burst, span, delivered, name)
            if reason is None:
                return keys_values(name, single, burst), keys_parts(name, span, steps)
        print(f"Speed: {reason}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
    print(f"Speed: no trial delivered the stimulus as specified in {BURST_ATTEMPTS} attempts;"
          f" this trial of {name} is missing")
    return keys_values(name, single, None), {}


def keys_values(name: str, single: float | None, burst: float | None) -> dict:
    """The values of one keystroke trial; the single keystroke is a bench of the empty one only."""
    if name == LARGE_BURST_BENCH:
        return {LARGE_BURST_BENCH: burst}
    return {"key-to-frame-single": single, EMPTY_BURST_BENCH: burst}


def keys_parts(name: str, span: float, steps: dict | None = None) -> dict:
    """How long the 200 keystrokes of the 16 MiB trial took to arrive; the empty one's single steps."""
    if name == LARGE_BURST_BENCH:
        return {LARGE_BURST_BENCH: {ARRIVAL_SEGMENT: span}}
    return single_parts("key-to-frame-single", steps or {})


def single_parts(name: str, steps: dict) -> dict:
    """The breakdown of one single keystroke bench: nothing when its segments were not marked."""
    return {name: steps} if steps else {}


def burst_failure(burst: float | None, span: float, delivered: int,
                  name: str = EMPTY_BURST_BENCH) -> str | None:
    """Why this trial's burst is not a value, in one phrase, or None when the stimulus arrived.

    The keystrokes are posted while the window thread is held, so they are in the queue together
    and the span of their input_received marks is how long the editor took to read them. Over the
    empty document that stays within BURST_SPAN_LIMIT_MS and a wider span means the poster was
    starved; over the 16 MiB document that span is the cost being measured, so it is recorded and
    never a reason for the trial to be missing (Issue #179).
    """
    if delivered < BURST_KEYS + 2:
        return f"only {delivered} of {BURST_KEYS + 2} keystrokes were measured by the window"
    if burst is None:
        return "no frame was presented after the 200 keystrokes"
    if name in (EMPTY_BURST_BENCH, LSP_BURST_BENCH, MINIMAP_BURST_BENCH) and \
            span > BURST_SPAN_LIMIT_MS:
        return f"the 200 keystrokes reached the window over {span:.1f} ms, not together"
    return None


def measured_single(marks: list, inputs: list) -> float | None:
    """inputs[1] and the frame that answered it in ms, or None when the pair was not measured."""
    if len(inputs) < 2:
        return None
    frame = frame_after(marks, inputs[1])
    if frame is None:
        return None
    return (frame - int(marks[inputs[1]]["qpcMicroseconds"])) / MICROSECONDS_PER_MILLISECOND


def measured_palette(marks: list) -> float | None:
    """The last input's first following frame in ms; opening and warmup must precede it."""
    inputs = input_indexes(marks)
    if len(inputs) < 3:
        return None
    last = inputs[-1]
    frame = frame_after(marks, last)
    if frame is None:
        return None
    return (frame - int(marks[last]["qpcMicroseconds"])) / MICROSECONDS_PER_MILLISECOND


def palette_trial(executable: Path, environment: dict, folder: Path,
                  document: Path) -> float | None:
    report = report_path(folder, "palette")
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)])
    try:
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        time.sleep(SETTLE_SECONDS)
        if not press_chord(window, VK_CONTROL, ord("P")):
            print("Speed: Ctrl+P did not reach the bench window; this palette trial is missing")
            close(window)
            process.wait(timeout=EXIT_SECONDS)
            return None
        # No milestone exposes candidate completion. This wait assumes arrival; it cannot prove it.
        time.sleep(PALETTE_WAIT_SECONDS)
        write_text(window, "f")
        time.sleep(WARMUP_SECONDS)
        # Keep the visible candidate count for review before the measured input, not inside its span.
        snapshot = folder / f"palette-{stamp()}-{process.pid}.png"
        try:
            capture_png(window, snapshot)
        except (WindowCovered, AssertionError, OSError) as unobserved:
            raise TrialNotObserved(f"candidate snapshot failed ({unobserved})") from unobserved
        print(f"Speed: palette candidate snapshot for review: {snapshot}")
        write_text(window, "0")
        time.sleep(SINGLE_KEY_SECONDS)
        close(window)
        changed_document = dismiss_dialog(process, IDNO, seconds=SETTLE_SECONDS)
        process.wait(timeout=EXIT_SECONDS)
        if changed_document:
            print("Speed: the palette input changed the document; this palette trial is missing")
            return None
    finally:
        stop(process)
    return measured_palette(observed_marks(report))


def bench_palette(executable: Path, environment: dict, folder: Path,
                  document: Path) -> tuple[dict, dict]:
    try:
        value = palette_trial(executable, environment, folder, document)
    except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
        print(f"Speed: {unobserved}; this trial of {PALETTE_BENCH} is missing")
        value = None
    return {PALETTE_BENCH: value}, {}


def bench_long_line(executable: Path, environment: dict, folder: Path,
                    document: Path, name: str = LONG_LINE_BENCH) -> tuple[dict, dict]:
    """key-to-frame-single over the long Japanese document: the same trial, another document.

    keys_trial posts the same warmup, single keystroke and 200 keystrokes as key-to-frame-single;
    only the single becomes a value here, so the 200 never decide whether the trial is repeated.
    A trial that delivered no observation is repeated as bench_keys repeats it (Issue #36), and a
    trial whose single keystroke was not answered by a frame is missing (#298).
    """
    for attempt in range(BURST_ATTEMPTS):
        try:
            single, _, _, _, steps = keys_trial(executable, environment, folder, document)
        except TrialNotObserved as unobserved:
            print(f"Speed: {unobserved}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
            continue
        return {name: single}, single_parts(name, steps if single is not None else {})
    print(f"Speed: no trial was observed in {BURST_ATTEMPTS} attempts;"
          f" this trial of {name} is missing")
    return {name: None}, {}


def bench_cpp(executable: Path, environment: dict, folder: Path,
              document: Path) -> tuple[dict, dict]:
    """key-to-frame-single over the C++ document: the same trial as the long line, another document.

    Every frame lexes the visible lines (ADR 0156), so the single keystroke carries the colouring.
    """
    return bench_long_line(executable, environment, folder, document, CPP_BENCH)


def bench_minimap(executable: Path, environment: dict, folder: Path,
                  document: Path) -> tuple[dict, dict]:
    """key-to-frame-single over the C++ document with the minimap on (#1017, ADR 0171 decision 6).

    The trial is bench_cpp's over its own profile, whose settings.v8 turns the minimap on; every
    frame copies the held bitmap once and redraws the band of the typed row.
    """
    return bench_long_line(executable, minimap_environment(environment), folder, document,
                           MINIMAP_BENCH)


def minimap_environment(environment: dict) -> dict:
    """The minimap profile's environment, its settings.v8 written for this trial (features=minimap)."""
    profile = OUTPUT / MINIMAP_PROFILE
    profile.mkdir(parents=True, exist_ok=True)
    minimap = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(minimap, {"features": "minimap"})
    return minimap


def bench_indent_guides(executable: Path, environment: dict, folder: Path,
                        document: Path) -> tuple[dict, dict]:
    """key-to-frame-single over the C++ document with the indent guides on (#1975, ADR 0193).

    The trial is bench_cpp's over its own profile, whose settings.v8 turns the guides on; every
    frame counts the indent of the visible lines and draws the guides under the text.
    """
    profile = OUTPUT / INDENT_GUIDES_PROFILE
    profile.mkdir(parents=True, exist_ok=True)
    guides = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(guides, {"features": "indentguides"})
    return bench_long_line(executable, guides, folder, document, INDENT_GUIDES_BENCH)


def bench_list(executable: Path, environment: dict, folder: Path,
               document: Path) -> tuple[dict, dict]:
    """key-to-frame-single over the C++ document with the invisible characters on (#1977, ADR 0193).

    The trial is bench_cpp's over its own profile, whose settings.v8 turns the marks on; every
    frame walks the visible lines for spaces, Tabs and line breaks and draws their marks.
    """
    profile = OUTPUT / LIST_PROFILE
    profile.mkdir(parents=True, exist_ok=True)
    marks = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(marks, {"features": "list"})
    return bench_long_line(executable, marks, folder, document, LIST_BENCH)


def bench_bracket_colors(executable: Path, environment: dict, folder: Path,
                         document: Path) -> tuple[dict, dict]:
    """key-to-frame-single over the bracket document with the bracket colors on (#2093, ADR 0193).

    The trial is bench_matchparen's over its own profile, whose settings.v8 turns the colors on; every
    frame counts the bracket depth of the visible lines and cuts the glyph runs at each bracket.
    """
    profile = OUTPUT / BRACKET_COLORS_PROFILE
    profile.mkdir(parents=True, exist_ok=True)
    colors = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(colors, {"features": "bracketcolors"})
    return bench_long_line(executable, colors, folder, document, BRACKET_COLORS_BENCH)


def bench_minimap_burst(executable: Path, environment: dict, folder: Path,
                        document: Path) -> tuple[dict, dict]:
    """key-to-frame-burst-200 over the C++ document with the minimap on (#1017, ADR 0171 decision 6).

    The trial is keys_trial over the minimap profile; it is repeated and recorded missing the way
    bench_keys repeats key-to-frame-burst-200 (Issue #30 / #36), with the same arrival span.
    """
    minimap = minimap_environment(environment)
    for attempt in range(BURST_ATTEMPTS):
        try:
            _, burst, span, delivered, _ = keys_trial(executable, minimap, folder, document)
        except TrialNotObserved as unobserved:
            reason = str(unobserved)
        else:
            reason = burst_failure(burst, span, delivered, MINIMAP_BURST_BENCH)
            if reason is None:
                return {MINIMAP_BURST_BENCH: burst}, {}
        print(f"Speed: {reason}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
    print(f"Speed: no trial delivered the stimulus as specified in {BURST_ATTEMPTS} attempts;"
          f" this trial of {MINIMAP_BURST_BENCH} is missing")
    return {MINIMAP_BURST_BENCH: None}, {}


def bench_matchparen(executable: Path, environment: dict, folder: Path,
                     document: Path) -> tuple[dict, dict]:
    """key-to-frame-single over the bracket document: the caret stays on the first `{`.

    Every typed character lands before that brace, so every frame searches its partner (ADR 0164).
    """
    return bench_long_line(executable, environment, folder, document, MATCHPAREN_BENCH)


api(kernel, "GetThreadTimes", w.BOOL, w.HANDLE, c.POINTER(c.c_ulonglong),
    c.POINTER(c.c_ulonglong), c.POINTER(c.c_ulonglong), c.POINTER(c.c_ulonglong))


def thread_cpu_ms(handle) -> float | None:
    """Kernel plus user time of that thread in ms, or None when Windows does not say."""
    times = [c.c_ulonglong() for _ in range(4)]
    if not kernel.GetThreadTimes(handle, *(c.byref(value) for value in times)):
        return None
    return (times[2].value + times[3].value) / FILE_TIME_TICKS_PER_MILLISECOND


def await_quiet(window, seconds: float = LARGE_SECONDS) -> bool:
    """Wait until the window thread spends almost no CPU for QUIET_SECONDS; False at the deadline.

    The measurement file is only written at exit, so a running trial cannot see its frames. Over
    the giant line one keystroke can take seconds, and a fixed sleep would post the next character
    while the previous one is still being laid out. A quiet window thread is the observable sign
    that it went back to its message loop after drawing; the marks still decide afterwards whether
    the measured keystroke came after the warmup's frame (ADR 0138).
    """
    thread = user.GetWindowThreadProcessId(window, None)
    handle = kernel.OpenThread(THREAD_QUERY_LIMITED_INFORMATION, False, thread) if thread else None
    if not handle:
        time.sleep(seconds)
        return False
    try:
        deadline = time.monotonic() + seconds
        since, used = time.monotonic(), thread_cpu_ms(handle)
        while time.monotonic() < deadline:
            time.sleep(QUIET_POLL_SECONDS)
            now, current = time.monotonic(), thread_cpu_ms(handle)
            if used is None or current is None:
                return False
            if current - used > QUIET_CPU_MS:
                since, used = now, current
            elif now - since >= QUIET_SECONDS:
                return True
        return False
    finally:
        kernel.CloseHandle(handle)


def keys_trial(executable: Path, environment: dict, folder: Path,
               document: Path | None = None,
               burst: bool = True,
               grid: bool = True,
               server: str | None = None) -> tuple[float | None, float | None, float, int, dict]:
    """One trial: single ms, 200 keystroke ms, how long the 200 took to arrive, keystrokes measured,
    and the single's segments (key_segments; {} when they were not marked).

    Either value is None when its own stimulus did not reach the window, and the caller repeats or
    records the trial as missing (Issue #30); the count is what the caller says in that line.
    TrialNotObserved leaves instead when the trial produced nothing to read at all (Issue #36).

    With burst=False the 200 keystrokes are not sent (ADR 0138 decision 3): the trial is the
    warmup and the single only, each posted after the window thread went quiet, and the single is
    a value only when the warmup's frame was presented before it was read. That trial answers the
    grid question first: grid=True is "yes" (ADR 0140 decision 8).

    With server (the language server's executable name) the trial waits for that server before the
    settle and the warmup (await_language_server, #995 L1d); the keystrokes are the same.
    """
    if not burst:
        return quiet_single_trial(executable, environment, folder, document, grid)
    if document is None:
        report = report_path(folder, "keys")
        process, window, _ = start(executable, environment, ["--measure", str(report)])
    else:
        report = report_path(folder, "keys-large")
        process, window, _ = start(executable, environment,
                                   ["--measure", str(report), str(document)], seconds=LARGE_SECONDS)
    try:
        # 隠れた窓は合成器が間引き、待機可能オブジェクトが何十 vsync も signal されないことがある
        # （打鍵 → 描画に 800 ms の外れ値が出る）。最前面に出し、取れるなら前景にもする。
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        # 覆われた窓は合成器に間引かれ、刺激が届いても値にならない。判定はしないが印は残す（#30）。
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        if server is not None:
            await_language_server(process, window, server)
        time.sleep(SETTLE_SECONDS)
        # 最初の 1 打鍵は捨てる。交換鎖が定常になる前の 1 枚は合成器の都合で何十 vsync も遅れる。
        write_text(window, "w")
        time.sleep(WARMUP_SECONDS)
        write_text(window, "a")
        time.sleep(SINGLE_KEY_SECONDS)
        if not post_together(window, lambda: write_text(window, "b" * BURST_KEYS)):
            print("Speed: the window thread could not be held; the burst was read as it was posted")
        time.sleep(BURST_SECONDS)
        close(window)
        # 本文を打ち替えたので閉じるときに未保存の確認が出る（ADR 0010 の決定 10）。
        # 痩せた机では 2.5 秒で出ないことがある。その試行は観測できていないので測り直す（#36）。
        if not dismiss_dialog(process, IDNO):
            raise TrialNotObserved("the unsaved confirmation never came up")
        process.wait(timeout=EXIT_SECONDS)
    finally:
        stop(process)
    marks = observed_marks(report)
    inputs = input_indexes(marks)
    single = measured_single(marks, inputs)
    steps = single_segments(marks, inputs)
    if len(inputs) < BURST_KEYS + 2:
        return single, None, 0.0, len(inputs), steps
    # inputs[0] は捨てる暖機の 1 打鍵。測るのは inputs[1] の 1 打鍵と、そのあとの 200 打鍵ちょうど
    # （実キーが紛れ込んでも数え間違えないように、後ろからではなく先頭から 200 を取る）。
    keys = inputs[2:2 + BURST_KEYS]
    started = int(marks[keys[0]]["qpcMicroseconds"])
    finished = frame_after(marks, keys[-1])
    span = (int(marks[keys[-1]]["qpcMicroseconds"]) - started) / MICROSECONDS_PER_MILLISECOND
    if finished is None:
        return single, None, span, len(inputs), steps
    return single, (finished - started) / MICROSECONDS_PER_MILLISECOND, span, len(inputs), steps


def quiet_single_trial(executable: Path, environment: dict, folder: Path,
                       document: Path, grid: bool) -> tuple[float | None, None, float, int, dict]:
    """keys_trial without the 200: warmup, then one keystroke, each after the window went quiet.

    The grid question is answered (grid is "yes") before anything else is sent to the window.
    """
    report = report_path(folder, "keys-giant")
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)], seconds=LARGE_SECONDS)
    try:
        if not answer_question(process, grid, seconds=LARGE_SECONDS):
            raise TrialNotObserved("the grid question never came up")
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        time.sleep(SETTLE_SECONDS)
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after opening the document")
        write_text(window, "w")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the warmup keystroke")
        write_text(window, "a")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the measured keystroke")
        close(window)
        if not dismiss_dialog(process, IDNO, seconds=LARGE_SECONDS):
            raise TrialNotObserved("the unsaved confirmation never came up")
        process.wait(timeout=LARGE_SECONDS)
    finally:
        stop(process)
    marks = observed_marks(report)
    inputs = input_indexes(marks)
    if len(inputs) >= 2:
        warmed = frame_after(marks, inputs[0])
        if warmed is None or warmed > int(marks[inputs[1]]["qpcMicroseconds"]):
            print("Speed: the measured keystroke was read before the warmup's frame was presented")
            return None, None, 0.0, len(inputs), {}
    return (measured_single(marks, inputs), None, 0.0, len(inputs),
            single_segments(marks, inputs))


def await_language_server(process, window, server: str) -> None:
    """Wait until server runs as the editor's child and the window thread went quiet (#995 L1d).

    The product marks no milestone for the server, and the measurement file is read only at exit.
    The editor starts the server when the document is opened (ADR 0160); the fake answers
    initialize at once and the editor sends didOpen on that answer, so a running child and a quiet
    window thread are the observable sign that both happened. A server that never runs within
    LARGE_SECONDS leaves the trial unobserved.
    """
    deadline = time.monotonic() + LARGE_SECONDS
    while server.lower() not in (name.lower() for name in child_names(process.pid)):
        if time.monotonic() >= deadline or process.poll() is not None:
            raise TrialNotObserved(f"the language server {server} never ran as the editor's child")
        time.sleep(QUIET_POLL_SECONDS)
    if not await_quiet(window):
        print("Speed: the window thread did not go quiet after the language server started")


def language_server_of(executable: Path) -> Path:
    """The fake language server of the same build as the measured exe; absent stops the run."""
    server = executable.resolve().parent / LSP_SERVER
    if not server.is_file():
        raise SystemExit(f"Speed: {server} is absent; build nib_fake_language_server in the same"
                         f" build folder as {executable.name} to measure the lsp- benches")
    return server


def lsp_environment(environment: dict, server: Path, argument: str) -> dict:
    """The lsp profile's environment, its settings.v8 written for this trial (lsp=on, cpp)."""
    profile = OUTPUT / LSP_PROFILE
    profile.mkdir(parents=True, exist_ok=True)
    lsp = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(lsp, {"lsp": "on"}, {"cpp": f'"{server}" {argument}'})
    return lsp


def bench_lsp_keys(executable: Path, environment: dict, folder: Path, document: Path,
                   server: Path) -> tuple[dict, dict]:
    """key-to-frame-single and -burst-200 over the C++ document with the fake --silent server on.

    The trial is keys_trial with the server awaited first; it is repeated and recorded missing the
    way bench_keys repeats key-to-frame-burst-200 (Issue #30 / #36), with the same arrival span.
    """
    lsp = lsp_environment(environment, server, LSP_KEYS_ARGUMENT)
    single = None
    for attempt in range(BURST_ATTEMPTS):
        try:
            single, burst, span, delivered, steps = keys_trial(executable, lsp, folder, document,
                                                               server=server.name)
        except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
            single, reason = None, str(unobserved)
        else:
            reason = burst_failure(burst, span, delivered, LSP_BURST_BENCH)
            if reason is None:
                return ({LSP_SINGLE_BENCH: single, LSP_BURST_BENCH: burst},
                        single_parts(LSP_SINGLE_BENCH, steps if single is not None else {}))
        print(f"Speed: {reason}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
    print(f"Speed: no trial delivered the stimulus as specified in {BURST_ATTEMPTS} attempts;"
          f" this trial of {LSP_BURST_BENCH} is missing")
    return {LSP_SINGLE_BENCH: single, LSP_BURST_BENCH: None}, {}


def frames_after(marks: list, index: int) -> list[int]:
    """Every frame_presented after that input, in order (qpcMicroseconds)."""
    return [int(entry["qpcMicroseconds"]) for entry in marks[index + 1:]
            if entry["milestone"] == "frame_presented"]


def ready_frames(marks: list, inputs: list) -> list[float] | None:
    """The first two frames after the last input, in ms from it, or None without two of them."""
    if len(inputs) < 2:
        return None
    frames = frames_after(marks, inputs[-1])
    if len(frames) < 2:
        return None
    read = int(marks[inputs[-1]]["qpcMicroseconds"])
    return [(frame - read) / MICROSECONDS_PER_MILLISECOND for frame in frames[:2]]


def measured_ready(marks: list, inputs: list) -> float | None:
    """The last input -> the second frame presented after it in ms, or None when it is not one.

    The first frame answers the keystroke; the diagnostics the server published for its didChange
    arrive afterwards through WorkCompleted and repaint, so the second frame stands for the frame
    that carries the underlines (an approximation: the product marks no diagnostics milestone).
    When the two shared one frame, the second frame is an unrelated later one; a second frame more
    than LSP_READY_GAP_MS after the first is that case and is not a value (#1217 R3-1).
    """
    frames = ready_frames(marks, inputs)
    if frames is None or frames[1] - frames[0] > LSP_READY_GAP_MS:
        return None
    return frames[1]


def lsp_ready_trial(executable: Path, environment: dict, folder: Path, document: Path,
                    server: str) -> float | None:
    """The warmup and one keystroke with the fake --diagnostics server, each after quiet."""
    report = report_path(folder, "keys-lsp-ready")
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)], seconds=LARGE_SECONDS)
    try:
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        await_language_server(process, window, server)
        time.sleep(SETTLE_SECONDS)
        write_text(window, "w")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the warmup keystroke")
        write_text(window, "a")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the measured keystroke")
        close(window)
        if not dismiss_dialog(process, IDNO, seconds=LARGE_SECONDS):
            raise TrialNotObserved("the unsaved confirmation never came up")
        process.wait(timeout=LARGE_SECONDS)
    finally:
        stop(process)
    marks = observed_marks(report)
    inputs = input_indexes(marks)
    # 観測できた試行ごとに 1 項（2 枚が無ければ None）。値にならなかった試行も残す（R3-1）。
    LSP_READY_FRAMES.append(ready_frames(marks, inputs))
    if len(inputs) < 2:
        print(f"Speed: {len(inputs)} inputs were read; the warmup and one more are needed")
        return None
    warmed = frames_after(marks, inputs[-2])
    if len(warmed) < 2 or warmed[1] > int(marks[inputs[-1]]["qpcMicroseconds"]):
        print("Speed: the measured keystroke was read before the warmup's diagnostics were drawn")
        return None
    value = measured_ready(marks, inputs)
    if value is None:
        print("Speed: fewer than two frames followed the measured keystroke, or the second came"
              f" more than {LSP_READY_GAP_MS} ms after the first")
    return value


def bench_lsp_ready(executable: Path, environment: dict, folder: Path, document: Path,
                    server: Path) -> tuple[dict, dict]:
    """lsp-diagnostics-ready; a trial not observed is repeated as bench_keys does."""
    lsp = lsp_environment(environment, server, LSP_READY_ARGUMENT)
    for attempt in range(BURST_ATTEMPTS):
        try:
            value = lsp_ready_trial(executable, lsp, folder, document, server.name)
        except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
            print(f"Speed: {unobserved}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
            continue
        return {LSP_READY_BENCH: value}, {}
    print(f"Speed: no trial was observed in {BURST_ATTEMPTS} attempts;"
          f" this trial of {LSP_READY_BENCH} is missing")
    return {LSP_READY_BENCH: None}, {}


def completion_environment(environment: dict, server: Path, name: str) -> dict:
    """That completion bench's own profile, its settings.v8 written for this trial (#2137).

    lsp=on with the fake --completion server for cpp; features=ghosttext for the ghost bench and
    features=no_ghosttext for the face bench, so the A/B holds whatever the default becomes.
    """
    profile = OUTPUT / COMPLETION_PROFILES[name]
    profile.mkdir(parents=True, exist_ok=True)
    completion = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(completion, {"lsp": "on", "features": COMPLETION_FEATURES[name]},
                   {"cpp": f'"{server}" {COMPLETION_ARGUMENT}'})
    return completion


def completion_single(marks: list, inputs: list) -> tuple[float | None, dict]:
    """The last input (the measured character) and its segments, after the warmup's frame.

    Ctrl+End and the trigger come first, so the warmup and the measured character are the last two
    inputs; a measured character read before the warmup's frame was presented is not a value.
    """
    if len(inputs) < 3:
        print(f"Speed: {len(inputs)} inputs were read; the trigger, the warmup and one more are"
              " needed")
        return None, {}
    pair = inputs[-2:]
    warmed = frame_after(marks, pair[0])
    if warmed is None or warmed > int(marks[pair[1]]["qpcMicroseconds"]):
        print("Speed: the measured keystroke was read before the warmup's frame was presented")
        return None, {}
    return measured_single(marks, pair), single_segments(marks, pair)


def completion_snapshot(window, folder: Path, pid: int) -> None:
    """Keep the window before the measured keystroke for review, outside its span (#2184).

    No milestone or state port tells whether the face is open (the palette bench says the same of
    its candidates), so the trial cannot prove it; the picture lets a reviewer see the face and the
    ghost. A picture that cannot be taken makes the trial unobserved.
    """
    snapshot = folder / f"completion-{stamp()}-{pid}.png"
    try:
        capture_png(window, snapshot)
    except (WindowCovered, AssertionError, OSError) as unobserved:
        raise TrialNotObserved(f"face snapshot failed ({unobserved})") from unobserved
    print(f"Speed: completion face snapshot for review: {snapshot}")


def completion_trial(executable: Path, environment: dict, folder: Path, document: Path,
                     server: str, keys: tuple | None = None) -> tuple[float | None, dict]:
    """Open the face with the trigger at the document end, then the warmup and one keystroke.

    keys replaces the three (key, what) pairs after Ctrl+End; the face snapshot is taken only for
    the completion benches' own keys (the word-start benches have no face before the measured key,
    #2257).
    """
    snapshot = keys is None
    if keys is None:
        keys = ((COMPLETION_TRIGGER, "the trigger (the face opens)"),
                (COMPLETION_WARMUP, "the warmup keystroke"),
                (COMPLETION_MEASURED, "the measured keystroke"))
    report = report_path(folder, "keys-completion")
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)], seconds=LARGE_SECONDS)
    try:
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        await_language_server(process, window, server)
        time.sleep(SETTLE_SECONDS)
        if not press_chord(window, VK_CONTROL, VK_END):
            raise TrialNotObserved("Ctrl+End could not be sent to the bench window")
        for index, (key, after) in enumerate(keys):
            if not await_quiet(window):
                print(f"Speed: the window thread did not go quiet before {after}")
            if snapshot and index == len(keys) - 1:
                completion_snapshot(window, folder, process.pid)
            write_text(window, key)
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the measured keystroke")
        close(window)
        if not dismiss_dialog(process, IDNO, seconds=LARGE_SECONDS):
            raise TrialNotObserved("the unsaved confirmation never came up")
        process.wait(timeout=LARGE_SECONDS)
    finally:
        stop(process)
    marks = observed_marks(report)
    return completion_single(marks, input_indexes(marks))


def bench_completion(executable: Path, environment: dict, folder: Path, document: Path,
                     server: Path, name: str) -> tuple[dict, dict]:
    """completion-face- / completion-ghost-single-key; a trial not observed is repeated (#2137)."""
    completion = completion_environment(environment, server, name)
    for attempt in range(BURST_ATTEMPTS):
        try:
            single, steps = completion_trial(executable, completion, folder, document,
                                             server.name)
        except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
            print(f"Speed: {unobserved}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
            continue
        return {name: single}, single_parts(name, steps if single is not None else {})
    print(f"Speed: no trial was observed in {BURST_ATTEMPTS} attempts; this trial of {name} is"
          " missing")
    return {name: None}, {}


def quick_suggest_environment(environment: dict, server: Path, name: str) -> dict:
    """That word-start bench's own profile, its settings.v8 written for this trial (#2257).

    lsp=on with the fake --silent server for cpp (the lsp-single-key server); features=quicksuggest
    or no_quicksuggest, so the A/B holds whatever the default becomes.
    """
    profile = OUTPUT / QUICK_SUGGEST_PROFILES[name]
    profile.mkdir(parents=True, exist_ok=True)
    quick = dict(environment, LOCALAPPDATA=str(profile), APPDATA=str(profile))
    write_settings(quick, {"lsp": "on", "features": QUICK_SUGGEST_FEATURES[name]},
                   {"cpp": f'"{server}" {LSP_KEYS_ARGUMENT}'})
    return quick


def bench_quick_suggest(executable: Path, environment: dict, folder: Path, document: Path,
                        server: Path, name: str) -> tuple[dict, dict]:
    """lsp-quick-suggest-off- / lsp-quick-suggest-key; a trial not observed is repeated (#2257)."""
    quick = quick_suggest_environment(environment, server, name)
    for attempt in range(BURST_ATTEMPTS):
        try:
            single, steps = completion_trial(executable, quick, folder, document, server.name,
                                             QUICK_SUGGEST_KEYS)
        except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
            print(f"Speed: {unobserved}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
            continue
        return {name: single}, single_parts(name, steps if single is not None else {})
    print(f"Speed: no trial was observed in {BURST_ATTEMPTS} attempts; this trial of {name} is"
          " missing")
    return {name: None}, {}


def bench_giant_single(executable: Path, environment: dict, folder: Path,
                       document: Path, grid: bool) -> tuple[dict, dict]:
    """One keystroke at the start of the one-line 16 MiB document; never repeated (ADR 0138).

    A trial can take minutes when the product cannot answer, so a trial that was not observed or
    timed out is missing at once instead of being repeated BURST_ATTEMPTS times.
    """
    try:
        single, _, _, _, steps = keys_trial(executable, environment, folder, document,
                                            burst=False, grid=grid)
    except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
        print(f"Speed: {unobserved}; this trial of {GIANT_SINGLE_BENCH} is missing")
        single, steps = None, {}
    return ({GIANT_SINGLE_BENCH: single},
            single_parts(GIANT_SINGLE_BENCH, steps if single is not None else {}))


def preview_single_trial(executable: Path, environment: dict, folder: Path,
                         document: Path) -> tuple[float | None, dict]:
    """quiet_single_trial over preview-1000.md after Ctrl+Shift+M opened the preview (#818).

    Returns the single in ms and its segments (key_segments), or (None, {}) when it is missing.

    The chord goes through SendInput (the window thread reads the modifiers), so its WM_KEYDOWN
    marks come first; the warmup and the measured keystroke are the last two inputs of the run.
    """
    report = report_path(folder, "keys-preview")
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)], seconds=LARGE_SECONDS)
    try:
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        time.sleep(SETTLE_SECONDS)
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after opening the document")
        if not press_combination(window, [VK_CONTROL, VK_SHIFT], VK_M):
            raise TrialNotObserved("Ctrl+Shift+M could not be sent")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after Ctrl+Shift+M")
        time.sleep(PREVIEW_TICK_SECONDS)
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the preview's tick")
        write_text(window, "w")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the warmup keystroke")
        write_text(window, "a")
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the measured keystroke")
        close(window)
        if not dismiss_dialog(process, IDNO, seconds=LARGE_SECONDS):
            raise TrialNotObserved("the unsaved confirmation never came up")
        process.wait(timeout=LARGE_SECONDS)
    finally:
        stop(process)
    marks = observed_marks(report)
    inputs = input_indexes(marks)
    if len(inputs) < 3:
        print(f"Speed: {len(inputs)} inputs were read; the chord, the warmup and one more are needed")
        return None, {}
    warmed = frame_after(marks, inputs[-2])
    if warmed is None or warmed > int(marks[inputs[-1]]["qpcMicroseconds"]):
        print("Speed: the measured keystroke was read before the warmup's frame was presented")
        return None, {}
    single = measured_single(marks, inputs[-2:])
    return single, (key_segments(marks, inputs[-1]) if single is not None else {})


def bench_preview_single(executable: Path, environment: dict, folder: Path,
                         document: Path) -> tuple[dict, dict]:
    """One keystroke with the preview open; a trial not observed is repeated as bench_keys does."""
    for attempt in range(BURST_ATTEMPTS):
        try:
            single, steps = preview_single_trial(executable, environment, folder, document)
        except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
            print(f"Speed: {unobserved}; repeating the trial ({attempt + 1}/{BURST_ATTEMPTS})")
            continue
        return {PREVIEW_BENCH: single}, single_parts(PREVIEW_BENCH, steps)
    print(f"Speed: no trial was observed in {BURST_ATTEMPTS} attempts;"
          f" this trial of {PREVIEW_BENCH} is missing")
    return {PREVIEW_BENCH: None}, {}


def split_keys(layout: str, other: bool) -> list[tuple[str, list[int], int]]:
    """The keystrokes that put the window into two panes before the warmup (ADR 0148 decisions 4/6/14).

    vertical is Ctrl+\\ and horizontal is Ctrl+Shift+\\ (VK_OEM_5, the JIS yen key). A pane that
    shows another document is made after the split, when both panes still show the same one:
    F6 to the other pane, Ctrl+T for an empty tab there, F6 back to the original document.
    Each step is (name, modifiers, key) and goes through press_combination, which needs the
    foreground. Whether the editor really split cannot be seen from inside the trial (there is no
    port that reads the frame's shape), so the record keeps panesRequested and these names and the
    design seat confirms the panes with eng/verify-window.py separately.
    """
    steps = [("Ctrl+\\", [VK_CONTROL], VK_OEM_5) if layout == "vertical"
             else ("Ctrl+Shift+\\", [VK_CONTROL, VK_SHIFT], VK_OEM_5)]
    if other:
        steps += [("F6", [], VK_F6), ("Ctrl+T", [VK_CONTROL], VK_T), ("F6", [], VK_F6)]
    return steps


api(user, "GetKeyboardLayout", c.c_ssize_t, w.DWORD)
api(user, "MapVirtualKeyExW", w.UINT, w.UINT, w.UINT, c.c_ssize_t)
api(user, "ToUnicodeEx", c.c_int, w.UINT, w.UINT, c.POINTER(c.c_ubyte), w.LPWSTR, c.c_int, w.UINT,
    c.c_ssize_t)


def characters_made(window, modifiers: list[int], key: int) -> int:
    """How many WM_CHAR TranslateMessage makes of the key with the modifiers held, in the window's layout.

    Ctrl+backslash and Ctrl+T make a control character in the common layouts and F6 none, but the
    layout decides, so it is asked (without changing the keyboard state) rather than tabled.
    """
    layout = user.GetKeyboardLayout(user.GetWindowThreadProcessId(window, None))
    state = (c.c_ubyte * 256)()
    for modifier in modifiers:
        state[modifier] = 0x80
    buffer = c.create_unicode_buffer(8)
    made = user.ToUnicodeEx(key, user.MapVirtualKeyExW(key, 0, layout), state, buffer, len(buffer),
                            TO_UNICODE_KEEP_STATE, layout)
    return max(made, 0)


def step_inputs(modifiers: list[int], characters: int) -> int:
    """input_received marks of one split step: a WM_KEYDOWN per modifier and the key, then WM_CHAR."""
    return len(modifiers) + 1 + characters


def paced_outcome(marks: list, expected: int) -> list[float]:
    """The PACED_KEYS values of a finished trial, or TrialNotObserved with the reason it is missing.

    expected is the split steps' inputs plus the warmup and PACED_KEYS: a lost or extra input would
    shift the last 101 onto a split keystroke, so any other count is missing (ADR 0120 decision 7).
    """
    observed = len(input_indexes(marks))
    if observed != expected:
        raise TrialNotObserved(f"input count mismatch: expected {expected}, observed {observed}")
    values = paced_values(marks)
    if values is None:
        raise TrialNotObserved(f"not every one of the {PACED_KEYS} keystrokes was answered in order")
    return values


def paced_values(marks: list, count: int = PACED_KEYS) -> list[float] | None:
    """input_received -> the next frame_presented of the last count keystrokes, or None (missing).

    The trial posts the warmup and then count characters, each after the window thread went quiet,
    and nothing after them, so they are the last count + 1 inputs: the split keystrokes before them
    leave input marks of their own (WM_KEYDOWN / WM_CHAR) whose number is not fixed. A keystroke is
    a value only when the frame of the keystroke before it was presented before it was read and a
    frame answered it; any keystroke that breaks either makes the whole trial missing, never a
    partial or substituted sample (ADR 0120 decision 7).
    """
    inputs = input_indexes(marks)
    if len(inputs) < count + 1:
        return None
    measured = inputs[-(count + 1):]
    values = []
    for previous, index in zip(measured, measured[1:]):
        read = int(marks[index]["qpcMicroseconds"])
        before = frame_after(marks, previous)
        answered = frame_after(marks, index)
        if before is None or before > read or answered is None:
            return None
        values.append((answered - read) / MICROSECONDS_PER_MILLISECOND)
    return values


def paced_keys_trial(executable: Path, environment: dict, folder: Path, document: Path | None,
                     steps: list, info: dict) -> list[float]:
    """One trial: the split steps, the warmup, then PACED_KEYS characters, each after a quiet window.

    "The next presentation" is observed the way quiet_single_trial observes it (await_quiet): the
    measurement file is written only at exit, and no shorter port exists, so each keystroke costs
    at least QUIET_SECONDS and a trial takes about a minute; its seconds are recorded. The values
    come from paced_outcome afterwards; a missing trial leaves as TrialNotObserved (ADR 0120
    decision 7), and a split key press_combination could not send is one: info is filled as the
    trial goes, so panesDelivered survives the exception.
    """
    report = report_path(folder, "paced")
    arguments = ["--measure", str(report)] + ([] if document is None else [str(document)])
    began = time.monotonic()
    process, window, _ = start(executable, environment, arguments, seconds=LARGE_SECONDS)
    info["panesDelivered"] = bool(steps)
    expected = PACED_KEYS + 1
    try:
        raise_window(window)
        if not take_foreground(window):
            print("Speed: the bench window did not take the foreground")
        covering = covered_by(window)
        if covering is not None:
            print(f"Speed: another window covers the bench window ({covering})")
        time.sleep(SETTLE_SECONDS)
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after opening the document")
        for name, modifiers, key in steps:
            expected += step_inputs(modifiers, characters_made(window, modifiers, key))
            if not press_combination(window, modifiers, key):
                info["panesDelivered"] = False
                print(f"Speed: {name} could not be sent (no foreground)")
                raise TrialNotObserved(SPLIT_KEYS_NOT_DELIVERED)
            if not await_quiet(window):
                print(f"Speed: the window thread did not go quiet after {name}")
        _, _, width, height = rectangle(window, user.GetClientRect)
        info["window"] = [width, height]
        for _ in range(PACED_KEYS + 1):
            write_text(window, PACED_CHARACTER)
            if not await_quiet(window):
                print("Speed: the window thread did not go quiet after a paced keystroke")
        close(window)
        if not dismiss_dialog(process, IDNO, seconds=LARGE_SECONDS):
            raise TrialNotObserved("the unsaved confirmation never came up")
        process.wait(timeout=LARGE_SECONDS)
    finally:
        stop(process)
    info["seconds"] = round(time.monotonic() - began, 1)
    marks = observed_marks(report)
    info["inputs"], info["inputsExpected"] = len(input_indexes(marks)), expected
    return paced_outcome(marks, expected)


def summarise_paced(values: list[float] | None) -> dict | None:
    """ADR 0120 decision 3 over one trial of exactly PACED_KEYS values; anything else is missing.

    The median is the mean of the 50th and 51st values in ascending order, the p95 is the 95th
    (nearest rank); the maximum and the count over PACED_BUDGET_MS are kept beside them. The
    verdict reads medianRawMs and p95RawMs, which are not rounded; medianMs and p95Ms are the same
    values rounded to 4 places, as summarise rounds, for the reader only.
    """
    if values is None or len(values) != PACED_KEYS:
        return None
    ordered = sorted(values)
    median, p95 = (ordered[49] + ordered[50]) / 2.0, ordered[94]
    return {"count": len(ordered),
            "medianMs": round(median, 4), "p95Ms": round(p95, 4),
            "medianRawMs": median, "p95RawMs": p95,
            "maximumMs": round(ordered[-1], 4),
            "minimumMs": round(ordered[0], 4),
            "over_16_7": sum(1 for value in ordered if value > PACED_BUDGET_MS),
            "samples": [round(value, 4) for value in values]}


def split_document(folder: Path, choice: str) -> Path | None:
    """One of the existing fixtures: no document, #179's 16 MiB file, or #291's long lines."""
    if choice == "large-16mib":
        return large_document(folder)
    if choice == "long-line":
        return long_line_document(folder)
    return None


def split_document_identity(choice: str, document: Path | None) -> dict:
    """What --split-verdict compares as "the same body": the choice, the name, size and SHA-256."""
    if document is None:
        return {"choice": choice, "path": None, "bytes": 0, "sha256": None}
    return {"choice": choice, "path": document.name, "bytes": document.stat().st_size,
            "sha256": file_sha256(document)}


def measure_split(build: Path, repetitions: int, bench: str, choice: str) -> dict:
    """repetitions trials of one split bench; each trial is kept and judged on its own.

    A trial that is not observed or not complete is missing and is not repeated (ADR 0120
    decision 7: no repeating until success).
    """
    become_dpi_aware()
    executable, environment, folder = prepare(build)
    document = split_document(folder, choice)
    layout, other = SPLIT_PANE_BENCHES.get(bench, ("none", False))
    steps = [] if bench == SPLIT_SINGLE_BENCH else split_keys(layout, other)
    trials, windows, seconds, reasons, delivered = [], [], [], [], []
    for _ in range(repetitions):
        info: dict = {}
        try:
            values = paced_keys_trial(executable, environment, folder, document, steps, info)
        except (TrialNotObserved, subprocess.TimeoutExpired) as unobserved:
            print(f"Speed: {unobserved}; this trial of {bench} is missing")
            trials.append(None)
            reasons.append(str(unobserved))
            delivered.append(info.get("panesDelivered", False))
            continue
        trials.append(summarise_paced(values))
        windows.append(info.get("window"))
        seconds.append(info.get("seconds"))
        delivered.append(info["panesDelivered"])
    same_window = bool(windows) and all(size == windows[0] for size in windows)
    return {"recordedAt": stamp(), "repetitions": repetitions, "machine": machine(),
            "bench": bench, "executableSha256": file_sha256(build),
            "document": split_document_identity(choice, document),
            "window": windows[0] if same_window else None,
            "layout": layout, "otherDocument": other,
            "panesRequested": bool(steps), "panesDelivered": bool(delivered) and all(delivered),
            "splitKeys": [name for name, _, _ in steps],
            "trialSeconds": seconds, "trials": trials,
            "missing": sum(1 for trial in trials if trial is None), "missingReasons": reasons,
            "values": {}, "breakdown": {}}


def describe_split(record: dict) -> str:
    lines = [f"Speed: {record['bench']} x {record['repetitions']} on"
             f" {record['machine']['fingerprint']} (document {record['document']['choice']},"
             f" window {record['window']}, keys {record['splitKeys']})"]
    for index, trial in enumerate(record["trials"]):
        if trial is None:
            lines.append(f"  trial {index + 1}: missing")
            continue
        lines.append(f"  trial {index + 1}: median {trial['medianMs']:.3f} ms,"
                     f" p95 {trial['p95Ms']:.3f} ms, max {trial['maximumMs']:.3f} ms,"
                     f" over {PACED_BUDGET_MS} ms: {trial['over_16_7']}")
    return "\n".join(lines)


def split_incomparable(single: dict, pane: dict) -> str | None:
    """Why the two records cannot be judged as one S/P pair, or None when they can."""
    if single.get("bench") != SPLIT_SINGLE_BENCH:
        return f"the first record is not {SPLIT_SINGLE_BENCH}"
    if pane.get("bench") not in SPLIT_PANE_BENCHES:
        return "the second record is not a split-pane bench"
    for key in ("document", "executableSha256", "window"):
        if single.get(key) is None or single.get(key) != pane.get(key):
            return f"{key} differs or is unknown"
    if len(single.get("trials", [])) != len(pane.get("trials", [])):
        return "the two records hold different numbers of trials"
    return None


def split_trial_verdict(single: dict | None, pane: dict | None) -> dict:
    """ADR 0120 decisions 2 and 3 over one S trial and the P trial in the same place."""
    if single is None or pane is None:
        return {"verdict": "unmeasurable"}
    # 丸める前の値で比べ、丸めるのは書くときだけ（境界の 0.0001 ms の内で向きを変えない）。
    difference = pane["medianRawMs"] - single["medianRawMs"]
    allowed = max(SPLIT_MEDIAN_FLOOR_MS, SPLIT_MEDIAN_RATIO * single["medianRawMs"])
    passed = difference <= allowed and pane["p95RawMs"] <= PACED_BUDGET_MS
    return {"verdict": "pass" if passed else "fail",
            "singleMedianMs": single["medianMs"], "paneMedianMs": pane["medianMs"],
            "singleP95Ms": single["p95Ms"], "paneP95Ms": pane["p95Ms"],
            "differenceMs": round(difference, 4), "allowedMs": round(allowed, 4),
            "singleOver16_7": single["over_16_7"], "paneOver16_7": pane["over_16_7"]}


def split_verdict(single: dict, pane: dict) -> dict:
    """The verdict of one S/P pair: incomparable, unmeasurable, fail or pass, trial by trial.

    perf-reference.json is never read or written here (ADR 0148 decision 14 / ADR 0138's form).
    """
    result = {"single": single.get("bench"), "pane": pane.get("bench"),
              "executableSha256": {"single": single.get("executableSha256"),
                                   "pane": pane.get("executableSha256")},
              "document": {"single": single.get("document"), "pane": pane.get("document")},
              "layout": pane.get("layout"), "otherDocument": pane.get("otherDocument"),
              "panesRequested": pane.get("panesRequested"),
              "panesDelivered": pane.get("panesDelivered"), "splitKeys": pane.get("splitKeys")}
    # 全試行が欠測の記録は窓の寸法も無いので、incomparable より先に欠測の理由を出す（Q-2）。
    if any(record.get("trials") and all(trial is None for trial in record["trials"])
           for record in (single, pane)):
        reasons = [*single.get("missingReasons", []), *pane.get("missingReasons", [])]
        return dict(result, verdict="unmeasurable", reasons=reasons)
    reason = split_incomparable(single, pane)
    if reason is not None:
        return dict(result, verdict="incomparable", reason=reason)
    trials = [split_trial_verdict(s, p) for s, p in zip(single["trials"], pane["trials"])]
    verdicts = {trial["verdict"] for trial in trials}
    verdict = ("unmeasurable" if not trials or "unmeasurable" in verdicts
               else "fail" if "fail" in verdicts else "pass")
    return dict(result, verdict=verdict, trials=trials)


def split_verdict_command(single_path: Path, pane_path: Path) -> int:
    """Print the verdict as one JSON object; 0 only for pass."""
    single = json.loads(Path(single_path).read_text(encoding="utf-8"))
    pane = json.loads(Path(pane_path).read_text(encoding="utf-8"))
    result = split_verdict(single, pane)
    print(json.dumps(result, indent=2))
    return 0 if result["verdict"] == "pass" else 1


def bench_giant_open(executable: Path, environment: dict, folder: Path,
                     document: Path, grid: bool) -> tuple[dict, dict]:
    """Process creation to the first frame that draws the body (body_presented, #546).

    The first frame_presented comes while the grid question waits, without the body (ADR 0140
    decision 2), so it says nothing about laying out the body. The question is answered first
    (grid is "yes"; a trial in which it never comes up is missing), and the window is asked to
    close only after its thread went quiet: a WM_CLOSE posted at once would be read before the
    WM_PAINT of the body. The process gets LARGE_SECONDS for each; one that does not exit is
    killed by stop() and the trial is missing (ADR 0138 decision 4), as is a finished file
    without body_presented. The value is processCreationToOriginMs plus the body_presented
    reading, as startup-window-shown adds window_shown's, minus the question's wait for its answer
    (question_shown -> question_answered, #689), which is the tool's reply and not the editor; the
    wait goes to the breakdown as QUESTION_WAIT_SEGMENT. An exe without those marks keeps the
    body_presented reading as is and no wait segment. --grid-answer no is treated the same way.
    """
    report = report_path(folder, "giant")
    # 問いに答えるのはダイアログのボタンで、窓に鍵を送らない（設定ファイル無しのまま測る）。
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)], seconds=LARGE_SECONDS,
                               bare_profile=True)
    try:
        if not answer_question(process, grid, seconds=LARGE_SECONDS):
            print(f"Speed: the grid question never came up; this trial of {GIANT_OPEN_BENCH}"
                  " is missing")
            return {GIANT_OPEN_BENCH: None}, {}
        if not await_quiet(window):
            print("Speed: the window thread did not go quiet after the grid answer")
        close(window)
        process.wait(timeout=LARGE_SECONDS)
    except subprocess.TimeoutExpired:
        print(f"Speed: the editor did not exit within {LARGE_SECONDS:.0f} seconds;"
              f" this trial of {GIANT_OPEN_BENCH} is missing")
    finally:
        stop(process)
    text = report.read_text(encoding="utf-8") if report.is_file() else ""
    marks = marks_of(text)
    if marks is None or not any(entry["milestone"] == BODY_MILESTONE for entry in marks):
        print(f"Speed: no frame drew the body; this trial of {GIANT_OPEN_BENCH} is missing")
        return {GIANT_OPEN_BENCH: None}, {}
    measured = json.loads(text)
    body = (float(measured["processCreationToOriginMs"])
            + first_reading(marks, BODY_MILESTONE) / MICROSECONDS_PER_MILLISECOND)
    parts = breakdown(measured)
    wait = question_wait(marks)
    if wait is not None:
        body -= wait
        parts[QUESTION_WAIT_SEGMENT] = wait
    return {GIANT_OPEN_BENCH: body}, {GIANT_OPEN_BENCH: parts}


def bench_large_file(executable: Path, environment: dict, folder: Path,
                     document: Path) -> tuple[dict, dict]:
    report = report_path(folder, "large")
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)], seconds=LARGE_SECONDS,
                               bare_profile=True)
    try:
        close(window)
        process.wait(timeout=EXIT_SECONDS)
    finally:
        stop(process)
    measured = read_report(report)
    return ({"open-large-file-16mib": float(measured["processCreationToFirstFrameMs"])},
            {"open-large-file-16mib": breakdown(measured)})


class ProcessMemoryCounters(c.Structure):
    """PROCESS_MEMORY_COUNTERS (psapi)."""
    _fields_ = [("cb", w.DWORD), ("PageFaultCount", w.DWORD),
                ("PeakWorkingSetSize", c.c_size_t), ("WorkingSetSize", c.c_size_t),
                ("QuotaPeakPagedPoolUsage", c.c_size_t), ("QuotaPagedPoolUsage", c.c_size_t),
                ("QuotaPeakNonPagedPoolUsage", c.c_size_t), ("QuotaNonPagedPoolUsage", c.c_size_t),
                ("PagefileUsage", c.c_size_t), ("PeakPagefileUsage", c.c_size_t)]


def peak_memory(process) -> tuple[int, int] | None:
    """The process's peak private bytes (PeakPagefileUsage) and peak working set, or None."""
    counters = ProcessMemoryCounters()
    counters.cb = c.sizeof(counters)
    psapi = c.WinDLL("psapi", use_last_error=True)
    psapi.GetProcessMemoryInfo.argtypes = [w.HANDLE, c.POINTER(ProcessMemoryCounters), w.DWORD]
    psapi.GetProcessMemoryInfo.restype = w.BOOL
    if not psapi.GetProcessMemoryInfo(int(process._handle), c.byref(counters), counters.cb):
        return None
    return int(counters.PeakPagefileUsage), int(counters.PeakWorkingSetSize)


# 試行ごとの private bytes と working set の山（測った順）。記録に値と並べて載せる。
LARGE_FILE_MEMORY: dict = {}


def bench_large_file_async(executable: Path, environment: dict, folder: Path, document: Path,
                           bench: str) -> tuple[dict, dict]:
    """Process creation -> the title names the document (the read on the worker was adopted).

    The value is taken by this script (the title is polled every TITLE_POLL_SECONDS from just
    before the process is created), so it carries that step. The report's marks give the startup
    breakdown and the first frame, which is drawn with the reading line before the document arrives
    (ADR 0159 decision 4); adoptedAfterFirstFrame is the time between the two.
    """
    report = report_path(folder, bench)
    begun = time.perf_counter()
    process, window, _ = start(executable, environment,
                               ["--measure", str(report), str(document)],
                               seconds=LARGE_FILE_SECONDS, bare_profile=True)
    adopted = None
    memory = None
    try:
        deadline = begun + LARGE_FILE_SECONDS
        while time.perf_counter() < deadline and process.poll() is None:
            if window_title(window).startswith(document.name):
                adopted = (time.perf_counter() - begun) * 1000.0
                break
            time.sleep(TITLE_POLL_SECONDS)
        memory = peak_memory(process)
        close(window)
        process.wait(timeout=LARGE_FILE_SECONDS)
    finally:
        stop(process)
    if adopted is None:
        print(f"Speed: {document.name} was not adopted; this trial of {bench} is missing")
        return {bench: None}, {}
    measured = read_report(report)
    parts = breakdown(measured)
    parts["adoptedAfterFirstFrame"] = adopted - float(measured["processCreationToFirstFrameMs"])
    if memory is not None:
        LARGE_FILE_MEMORY.setdefault(bench, []).append(memory)
    return {bench: adopted}, {bench: parts}


def spread(samples: dict) -> dict:
    """Median and range per startup segment; the samples themselves stay out (5 x 10 numbers)."""
    return {name: {"medianMs": round(statistics.median(values), 4),
                   "minimumMs": round(min(values), 4),
                   "maximumMs": round(max(values), 4)}
            for name, values in samples.items()}


def summarise(samples: dict, missing: dict) -> dict:
    """The valid trials of each bench, with the number of trials that delivered no stimulus.

    A bench with no valid trial keeps its place with samples [] and a null median, because the
    record must say "not measured" rather than leave the reader to notice an absence (Issue #30).
    """
    summary = {}
    for name, values in samples.items():
        gone = missing.get(name, 0)
        if not values:
            summary[name] = {"samples": [], "medianMs": None, "minimumMs": None,
                             "maximumMs": None, "missing": gone}
            continue
        summary[name] = {"samples": [round(value, 4) for value in values],
                         "medianMs": round(statistics.median(values), 4),
                         "minimumMs": round(min(values), 4),
                         "maximumMs": round(max(values), 4),
                         "missing": gone}
    return summary


def judged_samples(measured: dict) -> int | None:
    """How many trials of that bench became values, or None when the record lists no trials.

    A record written before Issue #30 lists its samples and has no "missing" key, so it reads as
    five valid trials. The small records eng/prove-gates.py writes to test the reference itself
    carry medians alone; those say nothing about delivery and are judged on the median.
    """
    samples = measured.get("samples")
    return None if samples is None else len(samples)


def run_benches(executable: Path, environment: dict, folder: Path, names: tuple,
                document: Path | None, palette: Path | None, long_line: Path | None = None,
                giant: Path | None = None, grid: bool = True, preview: Path | None = None,
                cpp: Path | None = None, large_files: dict | None = None,
                server: Path | None = None, matchparen: Path | None = None):
    """Only the required stimulus groups; a shared trial keeps its original stimulus (#272)."""
    if any(name in names for name in ("startup-first-frame", "startup-window-shown")):
        yield bench_startup(executable, environment, folder)
    if any(name in names for name in ("key-to-frame-single", EMPTY_BURST_BENCH)):
        yield bench_keys(executable, environment, folder)
    if "open-large-file-16mib" in names:
        yield bench_large_file(executable, environment, folder, document)
    if LARGE_BURST_BENCH in names:
        yield bench_keys(executable, environment, folder, document)
    if PALETTE_BENCH in names:
        yield bench_palette(executable, environment, folder, palette)
    if LONG_LINE_BENCH in names:
        yield bench_long_line(executable, environment, folder, long_line)
    if GIANT_OPEN_BENCH in names:
        yield bench_giant_open(executable, environment, folder, giant, grid)
    if GIANT_SINGLE_BENCH in names:
        yield bench_giant_single(executable, environment, folder, giant, grid)
    if PREVIEW_BENCH in names:
        yield bench_preview_single(executable, environment, folder, preview)
    if CPP_BENCH in names:
        yield bench_cpp(executable, environment, folder, cpp)
    if any(name in names for name in (LSP_SINGLE_BENCH, LSP_BURST_BENCH)):
        yield bench_lsp_keys(executable, environment, folder, cpp, server)
    if LSP_READY_BENCH in names:
        yield bench_lsp_ready(executable, environment, folder, cpp, server)
    if MATCHPAREN_BENCH in names:
        yield bench_matchparen(executable, environment, folder, matchparen)
    if MINIMAP_BENCH in names:
        yield bench_minimap(executable, environment, folder, cpp)
    if MINIMAP_BURST_BENCH in names:
        yield bench_minimap_burst(executable, environment, folder, cpp)
    if INDENT_GUIDES_BENCH in names:
        yield bench_indent_guides(executable, environment, folder, cpp)
    if LIST_BENCH in names:
        yield bench_list(executable, environment, folder, cpp)
    if BRACKET_COLORS_BENCH in names:
        yield bench_bracket_colors(executable, environment, folder, matchparen)
    for name in COMPLETION_BENCHES:
        if name in names:
            yield bench_completion(executable, environment, folder, cpp, server, name)
    for name in QUICK_SUGGEST_BENCHES:
        if name in names:
            yield bench_quick_suggest(executable, environment, folder, cpp, server, name)
    for bench, path in (large_files or {}).items():
        yield bench_large_file_async(executable, environment, folder, path, bench)


def measure(build: Path, repetitions: int, bench: str | None = None, grid: bool = True,
            large_folder: Path | None = None, names: tuple | None = None) -> dict:
    """Measure bench, the eight, or the names given (--pair names several at once, #2276)."""
    if names is None:
        names = BENCHES if bench is None else (bench,)
    become_dpi_aware()
    executable, environment, folder = prepare(build)
    document = (large_document(folder)
                if any(name in names for name in ("open-large-file-16mib", LARGE_BURST_BENCH))
                else None)
    palette = palette_document(folder) if PALETTE_BENCH in names else None
    # 文書の SHA-256 が #291 と違えば、どの試行も始める前に落ちる（#298）。
    long_line = long_line_document(folder) if LONG_LINE_BENCH in names else None
    # 1 行 16 MiB の文書も SHA-256 が違えば測らない（ADR 0138 決定 1）。
    giant = giant_line_document(folder) if any(name in names for name in GIANT_BENCHES) else None
    preview = preview_document(folder) if PREVIEW_BENCH in names else None
    lsp = any(name in names for name in LSP_BENCHES)
    # 補完の 2 本も同じ C++ の文書と同じ build の替え玉（#2137）。
    completion = any(name in names for name in (*COMPLETION_BENCHES, *QUICK_SUGGEST_BENCHES))
    # LSP の 3 本も構文の色分けと同じ C++ の文書（#995 L1d）。替え玉は測る exe と同じ build から。
    minimap = any(name in names for name in (MINIMAP_BENCH, MINIMAP_BURST_BENCH))
    guides = INDENT_GUIDES_BENCH in names or LIST_BENCH in names
    cpp = (cpp_document(folder) if CPP_BENCH in names or minimap or lsp or guides or completion
           else None)
    server = language_server_of(build) if lsp or completion else None
    matchparen = (matchparen_document(folder)
                  if MATCHPAREN_BENCH in names or BRACKET_COLORS_BENCH in names else None)
    # 512 MiB と 1 GiB の文書は大きいので、置き場を --large-folder で選べる（既定は out/speed）。
    large_files = {name: large_file_document(large_folder or folder, name)
                   for name in names if name in LARGE_FILE_BENCHES}
    LARGE_FILE_MEMORY.clear()
    LSP_READY_FRAMES.clear()
    samples: dict = {name: [] for name in names}
    # 刺激が届かなかった試行は値にせず数える（Issue #30）。中央値は残った試行から出す。
    missing: dict = {name: 0 for name in names}
    # 起動の内訳は区間ごとに 5 回ぶん貯めて、値と同じように中央値を出す（Issue #19）。
    # 16 MiB の 200 打鍵の到着の幅も同じ形で残す（#179）。
    segments: dict = {name: {} for name in BREAKDOWN_BENCHES if name in names}
    # 問いの待ちは値になった試行ごとに 1 つ（節目の無い古い exe は None・#689）。
    waits: list = []
    for _ in range(repetitions):
        for values, parts in run_benches(executable, environment, folder, names, document, palette,
                                         long_line, giant, grid, preview, cpp,
                                         large_files, server, matchparen):
            for name, value in values.items():
                if name not in samples:
                    continue
                if value is None:
                    missing[name] += 1
                else:
                    samples[name].append(value)
                    if name == GIANT_OPEN_BENCH:
                        waits.append(parts.get(name, {}).get(QUESTION_WAIT_SEGMENT))
            for name, run in parts.items():
                if name not in segments:
                    continue
                for segment, value in run.items():
                    segments[name].setdefault(segment, []).append(value)
    record = {"recordedAt": stamp(), "repetitions": repetitions, "machine": machine(),
              "values": summarise(samples, missing),
              "breakdown": {name: spread(values) for name, values in segments.items()}}
    if GIANT_OPEN_BENCH in names:
        record["values"][GIANT_OPEN_BENCH]["questionWaitMs"] = [
            None if wait is None else round(wait, 4) for wait in waits]
    if LSP_READY_BENCH in names:
        record["values"][LSP_READY_BENCH]["framesMs"] = [
            None if frames is None else [round(value, 4) for value in frames]
            for frames in LSP_READY_FRAMES]
    for name, peaks in LARGE_FILE_MEMORY.items():
        record["values"][name]["peakPrivateBytes"] = [peak[0] for peak in peaks]
        record["values"][name]["peakWorkingSetBytes"] = [peak[1] for peak in peaks]
    if large_files:
        name, path = next(iter(large_files.items()))
        record["document"] = {"path": path.name, "bytes": path.stat().st_size,
                              "lines": path.stat().st_size // LARGE_FILE_LINE_BYTES,
                              "sha256": LARGE_FILE_SHA256[name]}
    elif document is not None:
        record["document"] = {"path": document.name, "bytes": document.stat().st_size,
                              "lines": LARGE_LINES}
    elif giant is not None:
        record["document"] = {"path": giant.name, "bytes": giant.stat().st_size, "lines": 1}
        record["gridAnswer"] = "yes" if grid else "no"
    elif preview is not None:
        record["document"] = {"path": preview.name, "bytes": preview.stat().st_size,
                              "lines": PREVIEW_LINES, "sha256": PREVIEW_SHA256}
    elif cpp is not None:
        record["document"] = {"path": cpp.name, "bytes": cpp.stat().st_size,
                              "lines": CPP_LINES, "sha256": CPP_SHA256}
    elif matchparen is not None:
        record["document"] = {"path": matchparen.name, "bytes": matchparen.stat().st_size,
                              "lines": MATCHPAREN_LINES, "sha256": MATCHPAREN_SHA256}
    if server is not None:
        ready = LSP_READY_BENCH in names
        record["languageServer"] = {
            "executable": server.name, "sha256": file_sha256(server),
            "arguments": server_arguments(names),
            "readyFrame": "the second frame_presented after the keystroke (approximation)"
                          if ready else None,
            "readyGapLimitMs": LSP_READY_GAP_MS if ready else None}
    return record


def server_arguments(names) -> dict:
    """The fake server's argument of each bench in names that starts it (#2184 review 3)."""
    arguments = {LSP_SINGLE_BENCH: LSP_KEYS_ARGUMENT, LSP_BURST_BENCH: LSP_KEYS_ARGUMENT,
                 LSP_READY_BENCH: LSP_READY_ARGUMENT,
                 **{name: COMPLETION_ARGUMENT for name in COMPLETION_BENCHES},
                 **{name: LSP_KEYS_ARGUMENT for name in QUICK_SUGGEST_BENCHES}}
    return {name: argument for name, argument in arguments.items() if name in names}


def write_record(record: dict) -> Path:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    path = OUTPUT / f"{record['recordedAt']}.json"
    path.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    return path


def describe(record: dict) -> str:
    lines = [f"Speed: {record['repetitions']} runs on {record['machine']['fingerprint']}"
             f" ({record['machine']['cpu']} / {record['machine']['gpu']}"
             f" / {record['machine']['dpi']} dpi)"]
    for name in (*BENCHES, *OPTIONAL_BENCHES):
        if name not in record["values"]:
            continue
        value = record["values"][name]
        gone = value.get("missing", 0)
        note = f" (missing {gone} of {len(value['samples']) + gone})" if gone else ""
        if value["medianMs"] is None:
            lines.append(f"  {name}: no trial delivered the stimulus{note}")
            continue
        lines.append(f"  {name}: median {value['medianMs']:.3f} ms"
                     f" (min {value['minimumMs']:.3f}, max {value['maximumMs']:.3f})"
                     f" samples {value['samples']}{note}")
    # 内訳は CI のログからしか読めないので、必ず 1 行で出す（Issue #19）。
    for name in STARTUP_BENCHES:
        parts = record.get("breakdown", {}).get(name)
        if parts is None:
            continue
        written = " | ".join(f"{segment} {parts[segment]['medianMs']:.1f}"
                             for segment in (ORIGIN_SEGMENT, *STARTUP_MILESTONES)
                             if segment in parts)
        lines.append(f"  {name} breakdown (median ms): {written}")
        wait = parts.get(QUESTION_WAIT_SEGMENT)
        if wait is not None:
            lines.append(f"  {name} question wait (median ms, not in the value):"
                         f" {wait['medianMs']:.1f}")
        activation = parts.get(ACTIVATION_SEGMENT)
        if activation is not None:
            lines.append(f"  {name} activation after the first frame (median ms, not in the"
                         f" value): {activation['medianMs']:.1f}")
    # 単打の段（#844）。1 ms 前後の値なので 3 桁で出す。
    for name in SINGLE_BENCHES:
        parts = record.get("breakdown", {}).get(name)
        if not parts:
            continue
        written = " | ".join(f"{segment} {parts[segment]['medianMs']:.3f}"
                             for segment in KEY_MILESTONES if segment in parts)
        lines.append(f"  {name} breakdown (median ms): input_received -> {written}")
    return "\n".join(lines)


def compare(reference: dict, values: dict, recorded: dict) -> tuple[list[str], list[str]]:
    """The regressions, and separately the benches too few trials measured to judge (Issue #30).

    A median of one or two trials is not the bench, it is whatever the two trials that survived
    happened to be, so it is never called a regression. The caller turns the two lists into two
    exit codes, because "slower" and "not measured" are repaired in different places.
    """
    tolerance = reference["tolerance"]
    findings, unmeasurable = [], []
    for name in BENCHES:
        if name not in values:
            continue
        valid = judged_samples(values[name])
        if valid is not None and valid < MIN_VALID_SAMPLES:
            trials = valid + values[name].get("missing", 0)
            unmeasurable.append(f"QLT-014: {name}: only {valid} of {trials} trials delivered the"
                                " stimulus; not judged")
            continue
        against = recorded.get(name)
        if against is None:
            continue
        allowed = against["medianMs"] * (1.0 + tolerance["percent"] / 100.0)
        measured = values[name]["medianMs"]
        if measured > allowed and measured - against["medianMs"] > tolerance["floorMs"]:
            findings.append(f"QLT-014: {name}: {measured:.3f} ms exceeds {allowed:.3f} ms"
                            f" (reference {against['medianMs']:.3f} ms"
                            f" + {tolerance['percent']}% or {tolerance['floorMs']} ms)")
    return findings, unmeasurable


def adopt_one(reference_path: Path, record: dict, name: str) -> None:
    """Write one bench into a machine that already has references; nothing else is touched.

    Adding a bench must not move the four medians that were adopted earlier, because a reference
    that moves stops being the thing the gate compares against (ADR 0011 decision 5 / ADR 0013).
    """
    reference = json.loads(reference_path.read_text(encoding="utf-8"))
    identity = record["machine"]
    recorded = reference["machines"].get(identity["fingerprint"])
    if recorded is None:
        raise SystemExit(f"Speed: {identity['fingerprint']} has no reference yet;"
                         " adopt every bench once before adopting one of them")
    measured = record["values"][name]
    if measured["medianMs"] is None:
        raise SystemExit(f"Speed: {name} has no valid trial in this record; a reference is never"
                         " adopted from a bench that could not be measured")
    recorded["values"][name] = {"medianMs": measured["medianMs"],
                                "minimumMs": measured["minimumMs"],
                                "maximumMs": measured["maximumMs"]}
    reference_path.write_text(json.dumps(reference, ensure_ascii=False, indent=2) + "\n",
                              encoding="utf-8")
    print(f"Speed: adopted {name} for {identity['fingerprint']} into {reference_path}")


def adopt(reference_path: Path, record: dict) -> None:
    reference = json.loads(reference_path.read_text(encoding="utf-8"))
    identity = record["machine"]
    absent = [name for name in BENCHES if name not in record["values"]]
    if absent:
        raise SystemExit("Speed: adopting every bench requires a complete record;"
                         " use --adopt --bench <name> for a partial record")
    unmeasured = [name for name in BENCHES if record["values"][name]["medianMs"] is None]
    if unmeasured:
        raise SystemExit(f"Speed: {', '.join(unmeasured)} had no valid trial in this record;"
                         " a reference is never adopted from a bench that could not be measured")
    reference["machines"][identity["fingerprint"]] = {
        "cpu": identity["cpu"], "gpu": identity["gpu"], "dpi": identity["dpi"],
        "recordedAt": record["recordedAt"], "repetitions": record["repetitions"],
        "values": {name: {"medianMs": record["values"][name]["medianMs"],
                          "minimumMs": record["values"][name]["minimumMs"],
                          "maximumMs": record["values"][name]["maximumMs"]}
                   for name in BENCHES},
    }
    reference_path.write_text(json.dumps(reference, ensure_ascii=False, indent=2) + "\n",
                              encoding="utf-8")
    print(f"Speed: adopted {identity['fingerprint']} into {reference_path}")


def build_processes(images: list[str]) -> list[str]:
    """The build and test process names among the running images (gate58.sh's PROCS, #2276)."""
    return sorted(name for name in images if BUILD_PROCESSES.search(name))


def running_images() -> list[str]:
    """The image names tasklist lists now (one CSV row per process)."""
    listed = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, check=False)
    text = listed.stdout.decode("utf-8", errors="replace")
    return [row[0] for row in csv.reader(text.splitlines()) if row]


def watched(leg, images=running_images, seconds: float = PAIR_SAMPLE_SECONDS):
    """Run leg while counting the build processes: once before, every seconds, once after.

    The samples decide whether the round is valid before anyone reads the values (#2276), the way
    gate58.sh decides on the samples alone.
    """
    samples: list = []
    done = threading.Event()

    def sample() -> None:
        found = build_processes(images())
        samples.append({"at": stamp(), "count": len(found), "processes": found})

    def loop() -> None:
        while not done.wait(seconds):
            sample()

    sample()
    thread = threading.Thread(target=loop, daemon=True)
    thread.start()
    try:
        result = leg()
    finally:
        done.set()
        thread.join()
        sample()
    return result, samples


def pair_order(rounds: int) -> list[tuple[int, str]]:
    """(round, side) in the order the legs run: A B B A in every round."""
    return [(number, side) for number in range(1, rounds + 1) for side in PAIR_ORDER]


def run_pair(executables: dict, names: tuple, rounds: int, repetitions: int, measure_leg,
             watch=watched) -> list[dict]:
    """Every leg in pair_order, each measured by measure_leg(exe, repetitions, names) under watch."""
    legs = []
    for number, side in pair_order(rounds):
        print(f"Speed pair: round {number} {side} ({executables[side]})", flush=True)
        record, samples = watch(lambda: measure_leg(executables[side], repetitions, names))
        legs.append({"round": number, "side": side,
                     "values": {name: record["values"][name] for name in names
                                if name in record["values"]},
                     "buildProcessSamples": samples})
    return legs


def round_validity(legs: list[dict]) -> list[dict]:
    """A round is invalid when any sample of any of its legs found a build process."""
    validity = []
    for number in sorted({leg["round"] for leg in legs}):
        samples = [sample for leg in legs if leg["round"] == number
                   for sample in leg["buildProcessSamples"]]
        busy = [sample for sample in samples if sample["count"] > 0]
        validity.append({"round": number, "valid": not busy, "samples": len(samples),
                         "samplesWithBuildProcesses": len(busy),
                         "buildProcesses": sorted({name for sample in busy
                                                   for name in sample["processes"]})})
    return validity


def side_samples(legs: list[dict], name: str, side: str, rounds: set) -> list[float] | None:
    """The trials of one side over the rounds, or None when one of its legs gave no value."""
    values: list[float] = []
    for leg in legs:
        if leg["round"] not in rounds or leg["side"] != side:
            continue
        measured = leg["values"].get(name)
        if measured is None or not measured.get("samples"):
            return None
        values.extend(measured["samples"])
    return values or None


def difference(base: list[float] | None, candidate: list[float] | None) -> dict:
    """The medians of both sides and candidate - base, in ms and in percent of base."""
    if base is None or candidate is None:
        return {"baseMedianMs": None, "candidateMedianMs": None, "differenceMs": None,
                "differencePercent": None}
    base_median, candidate_median = statistics.median(base), statistics.median(candidate)
    gap = candidate_median - base_median
    return {"baseMedianMs": round(base_median, 4), "candidateMedianMs": round(candidate_median, 4),
            "differenceMs": round(gap, 4),
            "differencePercent": round(100.0 * gap / base_median, 2) if base_median else None}


def sign_of(value: float | None) -> int | None:
    return None if value is None else (value > 0) - (value < 0)


def pair_comparison(legs: list[dict], names: tuple, validity: list[dict]) -> dict:
    """Per bench: each round's difference, the difference over the valid rounds, and the signs.

    No verdict: "signsAgree" only says whether every valid round measured the bench and moved it
    the same way (#2276). Invalid rounds are kept per round but stay out of the overall numbers.
    """
    valid = {entry["round"] for entry in validity if entry["valid"]}
    comparison = {}
    for name in names:
        rounds = []
        for entry in validity:
            number = {entry["round"]}
            gap = difference(side_samples(legs, name, "base", number),
                             side_samples(legs, name, "candidate", number))
            rounds.append({"round": entry["round"], "valid": entry["valid"], **gap})
        signs = [sign_of(item["differenceMs"]) for item in rounds if item["valid"]]
        measured = bool(signs) and None not in signs
        comparison[name] = {
            **difference(side_samples(legs, name, "base", valid),
                         side_samples(legs, name, "candidate", valid)),
            "rounds": rounds, "validRounds": len(signs),
            "signsAgree": measured and len(set(signs)) == 1 and signs[0] != 0}
    return comparison


def describe_pair(record: dict) -> str:
    lines = [f"Speed pair: {record['roundCount']} rounds of A B B A, {record['repetitions']} trials"
             f" per leg on {record['machine']['fingerprint']}",
             f"  A (base)      {record['executables']['base']['path']}",
             f"  B (candidate) {record['executables']['candidate']['path']}"]
    for entry in record["roundValidity"]:
        if not entry["valid"]:
            lines.append(f"  round {entry['round']}: INVALID -- build processes in"
                         f" {entry['samplesWithBuildProcesses']} of {entry['samples']} samples"
                         f" ({', '.join(entry['buildProcesses'])})")
    for name, value in record["comparison"].items():
        rounds = " / ".join("--" if item["differenceMs"] is None
                            else f"{item['differenceMs']:+.3f}{'' if item['valid'] else '(invalid)'}"
                            for item in value["rounds"])
        if value["differenceMs"] is None:
            lines.append(f"  {name}: no difference over the valid rounds; rounds {rounds} ms")
            continue
        agreement = "signs agree" if value["signsAgree"] else "signs do not agree"
        percent = ("" if value["differencePercent"] is None
                   else f" ({value['differencePercent']:+.2f}%)")
        lines.append(f"  {name}: A {value['baseMedianMs']:.3f} ms, B {value['candidateMedianMs']:.3f}"
                     f" ms, B - A {value['differenceMs']:+.3f} ms{percent}; rounds {rounds} ms;"
                     f" {agreement} over {value['validRounds']} valid round(s)")
    return "\n".join(lines)


def pair_exit_code(record: dict) -> int:
    """2 when a round is invalid or a bench lacks a value in a valid leg; 0 otherwise (never 1)."""
    if any(not entry["valid"] for entry in record["roundValidity"]):
        return 2
    gaps = [item["differenceMs"] for value in record["comparison"].values()
            for item in value["rounds"]]
    return 2 if None in gaps else 0


def pair_record(executables: dict, names: tuple, rounds: int, repetitions: int,
                legs: list[dict], identity: dict) -> dict:
    validity = round_validity(legs)
    return {"recordedAt": stamp(), "kind": "pair", "order": "ABBA", "machine": identity,
            "roundCount": rounds, "repetitions": repetitions, "benches": list(names),
            "executables": {side: {"path": str(path), "sha256": file_sha256(path)}
                            for side, path in executables.items()},
            "roundValidity": validity, "comparison": pair_comparison(legs, names, validity),
            "legs": legs}


def pair(arguments, names: tuple) -> int:
    """--pair: measure, write out/speed/pair-<time>.json, print the differences (#2276)."""
    executables = {"base": arguments.pair[0], "candidate": arguments.pair[1]}
    grid = arguments.grid_answer == "yes"
    identity = machine()

    def leg(executable: Path, repetitions: int, benches: tuple) -> dict:
        return measure(executable, repetitions, grid=grid, large_folder=arguments.large_folder,
                       names=benches)

    legs = run_pair(executables, names, arguments.rounds, arguments.repetitions, leg)
    record = pair_record(executables, names, arguments.rounds, arguments.repetitions, legs,
                         identity)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    path = OUTPUT / f"pair-{record['recordedAt']}.json"
    path.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    print(describe_pair(record))
    print(f"Speed pair: recorded {path}")
    return pair_exit_code(record)


def gather(arguments) -> dict:
    """The values to judge: a record made now, or one that was measured earlier."""
    if arguments.values:
        record = json.loads(Path(arguments.values).read_text(encoding="utf-8"))
        return selected_record(record, arguments.bench)
    if arguments.bench in SPLIT_BENCHES:
        record = measure_split(arguments.executable, arguments.repetitions, arguments.bench,
                               arguments.split_document)
        print(describe_split(record))
        print(f"Speed: recorded {write_record(record)}")
        return record
    record = measure(arguments.executable, arguments.repetitions, arguments.bench,
                     arguments.grid_answer == "yes", arguments.large_folder)
    print(describe(record))
    print(f"Speed: recorded {write_record(record)}")
    return record


def selected_record(record: dict, name: str | None) -> dict:
    """Reuse older/partial records without inventing trials for benches that were never run."""
    if name is None:
        return record
    if name not in record["values"]:
        raise SystemExit(f"Speed: {name} is absent from this record; it was not measured")
    return dict(record, values={name: record["values"][name]},
                breakdown={name: record["breakdown"][name]}
                if name in record.get("breakdown", {}) else {})


def compared_benches(values: dict, recorded: dict) -> tuple:
    """Names with a reference and enough observed trials to compare, not merely a table entry."""
    return tuple(name for name in BENCHES if name in values and name in recorded
                 and (judged_samples(values[name]) is None
                      or judged_samples(values[name]) >= MIN_VALID_SAMPLES))


def check(arguments) -> int:
    reference_path = arguments.reference or REFERENCE
    reference = json.loads(reference_path.read_text(encoding="utf-8"))
    try:
        record = gather(arguments)
    except WindowUnavailable as unavailable:
        # 表示のある対話セッションが無い機械（CI の可能性）は記録して通す（ADR 0011 の決定 4）。
        print(f"Speed: window unavailable; recorded only ({unavailable})")
        return 0
    recorded = reference["machines"].get(record["machine"]["fingerprint"])
    if recorded is None:
        # 基準値の無い host は記録だけで通るが、どの host を判定しなかったかを言う（ADR 0016 の決定 3）。
        identity = record["machine"]
        # ダッシュは ASCII の -- で書く。この行は施主の cp932 の机でも CI でも出るが、U+2014 は
        # cp932 に無く（0x815C は U+2015）、print が UnicodeEncodeError で落ちてゲートが
        # 「退行」と言ってしまう。ファイル内の他の出力と docstring も同じ綴りを使っている。
        print(f"Speed: no reference for {identity['fingerprint']} ({identity['cpu']});"
              " recorded only -- QLT-014 is not judged on this host")
    references = {} if recorded is None else recorded["values"]
    findings, unmeasurable = compare(reference, record["values"], references)
    if recorded is not None:
        for name, value in record["values"].items():
            valid = judged_samples(value)
            if name not in references and (valid is None or valid >= MIN_VALID_SAMPLES):
                print(f"Speed: no reference for {name} on {record['machine']['fingerprint']};"
                      " recorded only -- this bench is not judged")
    for line in [*findings, *unmeasurable]:
        print(line)
    print(f"Speed: {len(compared_benches(record['values'], references))} benches checked,"
          f" {len(findings)} regression(s),"
          f" {len(unmeasurable)} unmeasurable")
    return exit_code(findings, unmeasurable)


def exit_code(findings: list, unmeasurable: list) -> int:
    """1 is a regression, 2 is a bench the machine could not measure, 0 is neither (Issue #30)."""
    if findings:
        return 1
    return 2 if unmeasurable else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record", action="store_true", help="measure and write out/speed")
    parser.add_argument("--adopt", action="store_true", help="write the medians into the reference")
    parser.add_argument("--bench", choices=BENCHES + OPTIONAL_BENCHES, action="append",
                        help="measure, record, compare or adopt this one bench only"
                             " (with --pair: repeat it to name several)")
    parser.add_argument("--pair", nargs=2, type=Path, metavar=("BASE_EXE", "CANDIDATE_EXE"),
                        help="measure the named benches with both executables in A B B A order"
                             " and print the differences, without a verdict (#2276)")
    parser.add_argument("--rounds", type=int, default=PAIR_ROUNDS,
                        help=f"A B B A rounds of --pair ({PAIR_ROUNDS})")
    parser.add_argument("--check", action="store_true", help="compare with this machine's reference")
    parser.add_argument("--executable", type=Path, default=ROOT / RELEASE_EXECUTABLE)
    parser.add_argument("--reference", type=Path, help="a reference file other than the canonical one")
    parser.add_argument("--values", type=Path, help="judge an earlier record instead of measuring")
    parser.add_argument("--repetitions", type=int,
                        help=f"trials per bench ({REPETITIONS}; 1 for the split benches)")
    parser.add_argument("--grid-answer", choices=("yes", "no"), default="yes",
                        help="the answer the giant benches give to the grid question (ADR 0140)")
    parser.add_argument("--split-document", choices=SPLIT_DOCUMENTS, default="empty",
                        help="the existing fixture the split benches type into")
    parser.add_argument("--large-folder", type=Path,
                        help="where the 512 MiB / 1 GiB documents are made and kept (out/speed)")
    parser.add_argument("--split-verdict", nargs=2, type=Path, metavar=("S_RECORD", "P_RECORD"),
                        help="judge an S and a P record of the split benches (ADR 0120)")
    arguments = parser.parse_args()
    benches = tuple(dict.fromkeys(arguments.bench or ()))
    if arguments.pair is not None:
        if not benches:
            parser.error("--pair needs at least one --bench")
        if any(name in SPLIT_BENCHES for name in benches):
            parser.error("the split benches are judged with --split-verdict, not --pair")
        if arguments.adopt or arguments.check or arguments.values:
            parser.error("--pair only records; it has no reference and no verdict (#2276)")
        if arguments.rounds < 1:
            parser.error("--rounds must be at least 1")
        if arguments.repetitions is None:
            arguments.repetitions = REPETITIONS
        return pair(arguments, benches)
    if len(benches) > 1:
        parser.error("name one --bench, or several only with --pair")
    arguments.bench = benches[0] if benches else None
    if arguments.split_verdict is not None:
        return split_verdict_command(*arguments.split_verdict)
    split = arguments.bench in SPLIT_BENCHES
    if arguments.repetitions is None:
        arguments.repetitions = 1 if split else REPETITIONS
    if split and (arguments.adopt or arguments.check or arguments.values):
        parser.error("the split benches are recorded with --record and judged with --split-verdict")
    if arguments.bench == PREVIEW_BENCH and (arguments.adopt or arguments.check or arguments.values):
        parser.error(f"{PREVIEW_BENCH} is recorded with --record only; it has no reference (#818)")
    if arguments.bench == CPP_BENCH and (arguments.adopt or arguments.check or arguments.values):
        parser.error(f"{CPP_BENCH} is recorded with --record only; it has no reference (#816)")
    if arguments.bench in LSP_BENCHES and (arguments.adopt or arguments.check or arguments.values):
        parser.error(f"{arguments.bench} is recorded with --record only; its reference is adopted"
                     " by hide after the L1 trial (ADR 0161 decision 7, D60)")
    if arguments.bench in (MINIMAP_BENCH, MINIMAP_BURST_BENCH) and (arguments.adopt or arguments.check
                                                                   or arguments.values):
        parser.error(f"{arguments.bench} is recorded with --record only; it has no reference"
                     " (#1017)")
    if arguments.bench == INDENT_GUIDES_BENCH and (arguments.adopt or arguments.check
                                                   or arguments.values):
        parser.error(f"{INDENT_GUIDES_BENCH} is recorded with --record only; it has no reference"
                     " (#1975)")
    if arguments.bench == LIST_BENCH and (arguments.adopt or arguments.check or arguments.values):
        parser.error(f"{LIST_BENCH} is recorded with --record only; it has no reference (#1977)")
    if arguments.bench == BRACKET_COLORS_BENCH and (arguments.adopt or arguments.check
                                                    or arguments.values):
        parser.error(f"{BRACKET_COLORS_BENCH} is recorded with --record only; it has no reference"
                     " (#2093)")
    if arguments.bench in COMPLETION_BENCHES and (arguments.adopt or arguments.check
                                                  or arguments.values):
        parser.error(f"{arguments.bench} is recorded with --record only; it has no reference"
                     " (#2137)")
    if arguments.bench in QUICK_SUGGEST_BENCHES and (arguments.adopt or arguments.check
                                                     or arguments.values):
        parser.error(f"{arguments.bench} is recorded with --record only; it has no reference"
                     " (#2257)")
    if arguments.bench == MATCHPAREN_BENCH and (arguments.adopt or arguments.check
                                                or arguments.values):
        parser.error(f"{MATCHPAREN_BENCH} is recorded with --record only; it has no reference"
                     " (#999)")
    if arguments.bench in LARGE_FILE_BENCHES and (arguments.adopt or arguments.check
                                                  or arguments.values):
        parser.error(f"{arguments.bench} is recorded with --record only; it has no reference"
                     " (ADR 0159)")
    if not (arguments.record or arguments.adopt or arguments.check):
        parser.error("one of --record, --adopt or --check is required")
    if arguments.check:
        return check(arguments)
    record = gather(arguments)
    if arguments.adopt and arguments.bench is not None:
        adopt_one(arguments.reference or REFERENCE, record, arguments.bench)
    elif arguments.adopt:
        adopt(arguments.reference or REFERENCE, record)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
