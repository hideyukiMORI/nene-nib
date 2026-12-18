"""Run one shard of the clang-tidy lines CMake writes for the build dir (ADR 0136 addendum, #2393).

The lines are the co-compile edges of `ninja -t commands` in a build dir configured with the
unchanged `CMAKE_CXX_CLANG_TIDY` (NENENIB_CLANG_TIDY=ON, the default). Each edge
`cmake -E __run_co_compile --tidy=<list> --source=<src> -- <compile>` runs as
`<list...> <src> -- <compile>`, which is what CMake's HandleTidy runs before compiling.
The shard of a line is its rank in the sorted lines modulo the shard count, so the shards of
one configure cover every line exactly once. Unreadable co-compile lines and an empty set fail.
Every shard logs the count and the SHA-256 of all sorted lines, so a run's record shows that the
shard jobs split the same set.
"""

import argparse
import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys
from collections.abc import Callable
from dataclasses import dataclass

CO_COMPILE = "__run_co_compile"
TIDY = re.compile(r'(?<!\S)--tidy=(?:"([^"]*)"|(\S+))')
SOURCE = re.compile(r'(?<!\S)--source=(?:"([^"]*)"|(\S+))')
SEPARATOR = " -- "
DESCRIPTION = "Run one shard of the clang-tidy lines CMake writes for the build dir."


class TidyLinesUnreadable(Exception):
    """The co-compile lines are missing or have a shape this tool does not know."""


@dataclass(frozen=True)
class TidyLine:
    edge: str
    tidy: tuple[str, ...]
    source: str
    compile: str

    def command(self) -> str:
        return subprocess.list2cmdline([*self.tidy, self.source, "--"]) + " " + self.compile


def quoted_or_bare(match: re.Match[str]) -> str:
    quoted = match.group(1)
    return quoted if quoted is not None else match.group(2)


def tidy_lines(commands: str) -> list[TidyLine]:
    lines = []
    for edge in commands.splitlines():
        if CO_COMPILE not in edge:
            continue
        head, separator, compile_line = edge.partition(SEPARATOR)
        tidy, source = TIDY.search(head), SOURCE.search(head)
        if not separator or not tidy or not source or not compile_line.strip():
            raise TidyLinesUnreadable(f"unreadable co-compile line: {edge}")
        tidy_list = quoted_or_bare(tidy).split(";")
        if not tidy_list[0]:
            raise TidyLinesUnreadable(f"empty tidy command: {edge}")
        lines.append(TidyLine(edge, tuple(tidy_list), quoted_or_bare(source), compile_line))
    if not lines:
        raise TidyLinesUnreadable("no clang-tidy co-compile lines: configure with NENENIB_CLANG_TIDY=ON")
    return lines


def lines_digest(lines: list[TidyLine]) -> str:
    return hashlib.sha256("\n".join(sorted(line.edge for line in lines)).encode("utf-8")).hexdigest()


def shard_lines(lines: list[TidyLine], shard: int, count: int) -> list[TidyLine]:
    if count < 1 or not 0 <= shard < count:
        raise ValueError(f"shard {shard} is outside 0..{count - 1}")
    ordered = sorted(lines, key=lambda line: line.edge)
    return [line for rank, line in enumerate(ordered) if rank % count == shard]


def run_line(line: TidyLine, build_dir: str) -> tuple[TidyLine, int, str]:
    done = subprocess.run(line.command(), cwd=build_dir, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")
    return line, done.returncode, done.stdout + done.stderr


def run_shard(commands: str, build_dir: str, shard: int, count: int, workers: int) -> int:
    lines = tidy_lines(commands)
    mine = shard_lines(lines, shard, count)
    print(f"clang-tidy lines: {len(lines)} in all (sha256 {lines_digest(lines)}); "
          f"shard {shard} of {count}: {len(mine)}", flush=True)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        for line, code, output in pool.map(lambda item: run_line(item, build_dir), mine):
            if output.strip():
                print(output, end="" if output.endswith("\n") else "\n", flush=True)
            if code:
                failed += 1
                print(f"clang-tidy failed ({code}): {line.source}", flush=True)
    print(f"shard {shard} of {count}: {len(mine)} lines, {failed} failed", flush=True)
    return 1 if failed else 0


def ninja_commands(build_dir: str) -> str:
    return subprocess.run(["ninja", "-C", build_dir, "-t", "commands"], capture_output=True, text=True,
                          encoding="utf-8", check=True).stdout


def main(argv: list[str], commands_of: Callable[[str], str] = ninja_commands) -> int:
    parser = argparse.ArgumentParser(description=DESCRIPTION)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--shard", type=int, required=True)
    parser.add_argument("--count", type=int, required=True)
    arguments = parser.parse_args(argv)
    try:
        return run_shard(commands_of(arguments.build_dir), arguments.build_dir, arguments.shard,
                         arguments.count, os.cpu_count() or 1)
    except Exception as error:  # noqa: BLE001 - ninja, a process launch or a worker failing must fail the shard
        print(f"QLT-002: the clang-tidy shard did not run: {type(error).__name__}: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
