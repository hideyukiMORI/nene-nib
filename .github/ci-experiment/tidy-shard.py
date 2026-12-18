"""#1753 experiment: run the exact clang-tidy lines CMake would run, split into shards.

The lines come from `ninja -t commands` of a build dir configured with the unchanged
CMAKE_CXX_CLANG_TIDY. Each `cmake -E __run_co_compile --tidy=<list> --source=<src> -- <compile>`
edge becomes `<list...> <src> -- <compile>`, which is what cmcmd.cxx HandleTidy runs.
Usage: tidy-shard.py <build-dir> <shard> <count> <out.json> [weights.json] [only-substring]
"""
import concurrent.futures
import hashlib
import json
import os
import re
import subprocess
import sys
import time

TIDY = re.compile(r'--tidy=(?:"([^"]*)"|(\S+))')
SOURCE = re.compile(r'--source=(?:"([^"]*)"|(\S+))')


def edges(build):
    lines = subprocess.run(["ninja", "-C", build, "-t", "commands"], capture_output=True, text=True,
                           check=True).stdout.splitlines()
    found = []
    for line in lines:
        if "__run_co_compile" not in line:
            continue
        tidy, source = TIDY.search(line), SOURCE.search(line)
        if not tidy or not source or " -- " not in line:
            raise SystemExit(f"unparsed co-compile line: {line}")
        compile_raw = line[line.index(" -- ") + 4:]
        tidy_args = (tidy.group(1) or tidy.group(2)).split(";")
        src = source.group(1) or source.group(2)
        key = hashlib.sha256(line.encode()).hexdigest()
        found.append({"key": key, "source": src, "tidy": tidy_args, "compile": compile_raw})
    return found


def assign(items, shard, count, weights):
    items.sort(key=lambda e: (e["source"], e["key"]))
    if not weights:
        return [e for i, e in enumerate(items) if i % count == shard]
    # Longest-processing-time first, deterministic: same input gives the same split in every shard job.
    loads = [0.0] * count
    mine = []
    for e in sorted(items, key=lambda e: (-weights.get(e["source"], 5.0), e["source"], e["key"])):
        target = min(range(count), key=lambda k: (loads[k], k))
        loads[target] += weights.get(e["source"], 5.0)
        if target == shard:
            mine.append(e)
    return mine


def run(build, e):
    command = subprocess.list2cmdline(e["tidy"] + [e["source"], "--"]) + " " + e["compile"]
    start = time.perf_counter()
    done = subprocess.run(command, cwd=build, capture_output=True, text=True, errors="replace")
    return {"key": e["key"], "source": e["source"], "seconds": round(time.perf_counter() - start, 2),
            "rc": done.returncode, "output": (done.stdout + done.stderr)[-4000:] if done.returncode else ""}


def main():
    build, shard, count, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    weights = json.load(open(sys.argv[5], encoding="utf-8")) if len(sys.argv) > 5 and sys.argv[5] != "-" else {}
    every = edges(build)
    if len(sys.argv) > 6:
        every = [e for e in every if sys.argv[6] in e["source"]]
    mine = assign(list(every), shard, count, weights)
    print(f"co-compile edges: {len(every)}; shard {shard}/{count}: {len(mine)}", flush=True)
    if every:
        sample = every[0]
        print("sample:", subprocess.list2cmdline(sample["tidy"] + [sample["source"], "--"]), sample["compile"][:300])
    start = time.perf_counter()
    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count()) as pool:
        for r in pool.map(lambda e: run(build, e), mine):
            results.append(r)
            if r["rc"]:
                print(f"FAIL {r['source']}\n{r['output']}", flush=True)
    wall = round(time.perf_counter() - start, 1)
    failed = sum(1 for r in results if r["rc"])
    print(f"shard {shard}: {len(results)} lines, {failed} failed, wall {wall} s, "
          f"cpu-sum {round(sum(r['seconds'] for r in results), 1)} s")
    json.dump({"shard": shard, "count": count, "all_keys": sorted(e["key"] for e in every),
               "all_compiles": sorted(e["compile"] for e in every), "wall": wall, "results": results},
              open(out, "w", encoding="utf-8"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
