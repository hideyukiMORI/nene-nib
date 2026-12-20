"""List the worktrees whose work has landed and remove the ones that are safe to remove (#2408).

Without --remove nothing is changed. A worktree is removed only when its work has landed and it is safe:

- landed: the branch's PRs are MERGED or CLOSED and none is OPEN; a branch without a PR is landed when the
  Issue named by the number in the branch name is CLOSED. Named branches and heads (--branch / --head, given
  by eng/merge-pr.py right after its merge) count as landed without reading GitHub.
- safe: no change to a tracked file; nothing untracked but `out/`, build outputs (`build`, `build-*`) and
  Python's `__pycache__`; HEAD reachable from a remote branch or another local branch; on a branch (a
  detached HEAD is listed, never removed); not locked; not the main checkout or the worktree this runs in.

A `build` junction (D:/NeNeNib/scripts/20261217/move-build.ps1) is read from the junction itself; the
junction is removed first, then the worktree, then the output it pointed to. Branches are never deleted.
Every worktree that is kept is printed with its reason; nothing is skipped silently.
"""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
REPOSITORY = "github.com/hideyukiMORI/nene-nib"
BRANCH_ISSUE = re.compile(r"(?:^|/)([1-9][0-9]*)(?:-|$)")
BUILD_OUTPUT = re.compile(r"build(?:-[^/]*)?")
LANDED_STATES = ("MERGED", "CLOSED")


@dataclass(frozen=True)
class Tree:
    path: str
    head: str | None
    branch: str | None
    prunable: bool = False
    locked: bool = False


@dataclass(frozen=True)
class Verdict:
    remove: bool
    reason: str


def run_git(arguments: list[str], cwd: str | Path = ROOT) -> subprocess.CompletedProcess:
    return subprocess.run(["git", *arguments], cwd=cwd, shell=False, capture_output=True, text=True,
                          encoding="utf-8", timeout=120, check=False)


def run_gh(arguments: list[str]) -> subprocess.CompletedProcess:
    return subprocess.run(["gh", *arguments], cwd=ROOT, shell=False, capture_output=True, text=True,
                          encoding="utf-8", timeout=120, check=False)


def checked(result: subprocess.CompletedProcess, what: str) -> str:
    if result.returncode:
        raise RuntimeError(f"{what} failed ({result.returncode}): {result.stderr.strip()}")
    return result.stdout


def writable_retry(function, path, _error) -> None:
    """shutil.rmtree's onexc: a read-only file (git objects, some build outputs) is made writable once."""
    os.chmod(path, stat.S_IWRITE)
    function(path)


def remove_output(path: str) -> None:
    shutil.rmtree(path, onexc=writable_retry)


def same_path(left: str, right: str) -> bool:
    return os.path.normcase(os.path.normpath(left)) == os.path.normcase(os.path.normpath(right))


def parse_worktrees(porcelain: str) -> list[Tree]:
    """`git worktree list --porcelain`; the first entry is the main checkout."""
    trees = []
    for block in porcelain.replace("\r\n", "\n").strip().split("\n\n"):
        fields = {}
        for line in block.splitlines():
            key, _, value = line.partition(" ")
            fields[key] = value
        if "worktree" not in fields:
            continue
        branch = fields.get("branch")
        trees.append(Tree(path=fields["worktree"], head=fields.get("HEAD"),
                          branch=branch.removeprefix("refs/heads/") if branch else None,
                          prunable="prunable" in fields, locked="locked" in fields))
    return trees


def status_paths(porcelain_z: str) -> list[tuple[str, str]]:
    """`git status --porcelain=v1 -z`: (XY, path); a rename's old path is dropped."""
    entries, parts = [], porcelain_z.split("\0")
    index = 0
    while index < len(parts):
        entry = parts[index]
        index += 1
        if not entry:
            continue
        code, path = entry[:2], entry[3:]
        if code[0] in "RC":
            index += 1
        entries.append((code, path))
    return entries


def leftover(entries: list[tuple[str, str]]) -> list[str]:
    """What would be lost: tracked changes, and untracked paths other than out/, build outputs, __pycache__."""
    lost = []
    for code, path in entries:
        parts = [part for part in path.split("/") if part]
        disposable = code in ("??", "!!") and bool(parts) and (
            parts[0] == "out" or BUILD_OUTPUT.fullmatch(parts[0]) is not None or "__pycache__" in parts)
        if not disposable:
            lost.append(f"{code} {path}")
    return lost


def issue_number(branch: str) -> int | None:
    found = BRANCH_ISSUE.search(branch)
    return None if found is None else int(found.group(1))


def landed(branch: str, prs: list[dict], issue_state: str | None) -> Verdict:
    """Has the branch's work landed? `prs` are this branch's PRs; `issue_state` is read only without a PR."""
    open_prs = [pr["number"] for pr in prs if pr.get("state") == "OPEN"]
    if open_prs:
        return Verdict(False, "OPEN PR " + ", ".join(f"#{number}" for number in open_prs))
    if prs:
        unknown = [pr for pr in prs if pr.get("state") not in LANDED_STATES]
        if unknown:
            return Verdict(False, f"PR #{unknown[0].get('number')} is {unknown[0].get('state')}")
        return Verdict(True, "PR " + ", ".join(f"#{pr['number']} {pr['state']}" for pr in prs))
    number = issue_number(branch)
    if number is None:
        return Verdict(False, "no PR and no Issue number in the branch name")
    if issue_state == "CLOSED":
        return Verdict(True, f"no PR; Issue #{number} CLOSED")
    return Verdict(False, f"no PR; Issue #{number} is {issue_state}")


def build_target(tree_path: str, isjunction, readlink) -> tuple[str | None, str | None]:
    """The output a `build` junction points to, or a reason not to touch it."""
    link = os.path.join(tree_path, "build")
    if not isjunction(link):
        return None, None
    target = readlink(link).removeprefix("\\\\?\\")
    if not os.path.isabs(target):
        return None, f"build junction points to a relative path {target!r}"
    if os.path.basename(os.path.normpath(target)).casefold() != os.path.basename(
            os.path.normpath(tree_path)).casefold():
        return None, f"build junction points to {target}, not an output named after the worktree"
    return target, None


def safety(tree: Tree, lost: list[str], reached: list[str], junction_problem: str | None) -> Verdict:
    """Is removing the worktree safe? `reached` are the refs containing HEAD other than its own branch."""
    if tree.branch is None:
        return Verdict(False, "detached HEAD (no branch): remove by hand")
    if tree.prunable:
        return Verdict(False, "the directory is missing (git worktree prune)")
    if tree.locked:
        return Verdict(False, "locked")
    if lost:
        shown = "; ".join(lost[:3]) + (f"; and {len(lost) - 3} more" if len(lost) > 3 else "")
        return Verdict(False, f"would lose {shown}")
    if not reached:
        return Verdict(False, f"HEAD {tree.head} is not reachable from a remote branch or another local branch")
    if junction_problem is not None:
        return Verdict(False, junction_problem)
    return Verdict(True, "clean")


def judge(work: Verdict, safe: Verdict) -> Verdict:
    if not work.remove:
        return Verdict(False, f"not landed: {work.reason}")
    if not safe.remove:
        return Verdict(False, f"landed ({work.reason}) but {safe.reason}")
    return Verdict(True, f"landed ({work.reason}), clean")


class Repository:
    """The reads and the removal; git and gh are injected like eng/merge-pr.py's runner."""

    def __init__(self, git=run_git, gh=run_gh, isjunction=os.path.isjunction, readlink=os.readlink,
                 unlink_junction=os.rmdir, remove_tree=remove_output, here: str | None = None,
                 root: str | Path = ROOT):
        self.git, self.gh, self.root = git, gh, root
        self.isjunction, self.readlink = isjunction, readlink
        self.unlink_junction, self.remove_tree = unlink_junction, remove_tree
        self.here = here if here is not None else os.getcwd()
        self.issues: dict[int, str] = {}

    def worktrees(self) -> list[Tree]:
        return parse_worktrees(checked(self.git(["worktree", "list", "--porcelain"]), "git worktree list"))

    def own(self, trees: list[Tree]) -> list[str]:
        """The main checkout, this tool's checkout and the worktree it runs in are never removed."""
        paths = [trees[0].path] if trees else []
        for place in (str(self.root), self.here):
            result = self.git(["rev-parse", "--show-toplevel"], place)
            if not result.returncode and result.stdout.strip():
                paths.append(result.stdout.strip())
        return paths

    def lost(self, tree: Tree) -> list[str]:
        status = checked(self.git(["status", "--porcelain=v1", "-z", "--untracked-files=normal",
                                   "--ignored=traditional"], tree.path), f"git status in {tree.path}")
        return leftover(status_paths(status))

    def reached(self, tree: Tree) -> list[str]:
        refs = checked(self.git(["for-each-ref", "--contains", tree.head, "--format=%(refname)",
                                 "refs/heads", "refs/remotes"]), "git for-each-ref")
        return [ref for ref in refs.splitlines() if ref and ref != f"refs/heads/{tree.branch}"]

    def pull_requests(self) -> dict[str, list[dict]]:
        listed = json.loads(checked(self.gh(["pr", "list", "--repo", REPOSITORY, "--state", "all", "--limit",
                                             "10000", "--json", "number,state,headRefName"]), "gh pr list"))
        by_branch: dict[str, list[dict]] = {}
        for pr in listed:
            by_branch.setdefault(pr["headRefName"], []).append({"number": pr["number"], "state": pr["state"]})
        return by_branch

    def issue_state(self, number: int) -> str:
        if number not in self.issues:
            view = json.loads(checked(self.gh(["issue", "view", str(number), "--repo", REPOSITORY,
                                               "--json", "state"]), f"gh issue view {number}"))
            self.issues[number] = view.get("state")
        return self.issues[number]

    def safe(self, tree: Tree) -> tuple[Verdict, str | None]:
        """A worktree that cannot be read (half removed, its .git gone) is kept with the reason."""
        if tree.branch is None or tree.prunable or tree.locked:
            return safety(tree, [], [], None), None
        try:
            target, problem = build_target(tree.path, self.isjunction, self.readlink)
            return safety(tree, self.lost(tree), self.reached(tree), problem), target
        except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
            return Verdict(False, f"could not be read: {error}"), None

    def remove(self, tree: Tree, target: str | None) -> str:
        """Junction first (never through it), then the worktree, then the output. Returns what was done."""
        if target is not None:
            self.unlink_junction(os.path.join(tree.path, "build"))
        result = self.git(["worktree", "remove", "--force", tree.path])
        if result.returncode:
            left = f"; the build junction was removed and its output {target} is left" if target else ""
            raise RuntimeError(f"git worktree remove failed ({result.returncode}): {result.stderr.strip()}{left}")
        if target is not None and os.path.isdir(target):
            self.remove_tree(target)
            return f"removed (and its build output {target})"
        return "removed"


def line(out, action: str, tree_or_name: str, branch: str | None, reason: str) -> None:
    print(f"{action}\t{tree_or_name}\t{branch or '-'}\t{reason}", file=out, flush=True)


def act(repo: Repository, tree: Tree, verdict: Verdict, target: str | None, remove: bool, out) -> bool:
    if not verdict.remove:
        line(out, "KEEP", tree.path, tree.branch, verdict.reason)
        return False
    if not remove:
        line(out, "REMOVABLE", tree.path, tree.branch, verdict.reason + (f"; build output {target}" if target else ""))
        return True
    try:
        done = repo.remove(tree, target)
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        line(out, "FAILED", tree.path, tree.branch, f"{type(error).__name__}: {error}")
        return False
    line(out, "REMOVED", tree.path, tree.branch, done)
    return True


def survey(repo: Repository, remove: bool, outputs_root: str | None, out=sys.stdout) -> int:
    """Every worktree, landed or not; the output folders under outputs_root no junction points to."""
    trees = repo.worktrees()
    own = repo.own(trees)
    prs = repo.pull_requests()
    targets = []
    for tree in trees:
        if any(same_path(tree.path, path) for path in own):
            line(out, "KEEP", tree.path, tree.branch, "the main checkout or the worktree this runs in")
            continue
        if tree.branch is None:
            line(out, "KEEP", tree.path, None, f"detached HEAD {tree.head}: never removed automatically")
            continue
        branch_prs = prs.get(tree.branch, [])
        number = issue_number(tree.branch)
        state = repo.issue_state(number) if not branch_prs and number is not None else None
        safe, target = repo.safe(tree)
        if target is not None:
            targets.append(target)
        act(repo, tree, judge(landed(tree.branch, branch_prs, state), safe), target, remove, out)
    if outputs_root is not None:
        for entry in sorted(Path(outputs_root).iterdir()):
            if entry.is_dir() and not any(same_path(str(entry), target) for target in targets):
                line(out, "ORPHAN", str(entry), None, "no worktree's build junction points here (listed only)")
    return 0


def tidy_named(branches: list[str], heads: list[str], remove: bool, out=sys.stderr,
               repo: Repository | None = None) -> list[str]:
    """For eng/merge-pr.py right after a merge: only the worktrees on these branches or at these heads.

    The caller has just seen them land, so GitHub is not read again. Returns the removed paths.
    """
    repo = repo if repo is not None else Repository()
    trees = repo.worktrees()
    own = repo.own(trees)
    removed, matched = [], set()
    for tree in trees:
        named = tree.branch is not None and (tree.branch in branches or tree.head in heads)
        if not named:
            continue
        matched.update({tree.branch, tree.head})
        if any(same_path(tree.path, path) for path in own):
            line(out, "KEEP", tree.path, tree.branch, "the main checkout or the worktree this runs in")
            continue
        safe, target = repo.safe(tree)
        if act(repo, tree, judge(Verdict(True, "merged just now"), safe), target, remove, out) and remove:
            removed.append(tree.path)
    for name in [*branches, *heads]:
        if name not in matched:
            line(out, "NONE", name, None, "no worktree on this branch or at this head")
    return removed


def main(argv=None, repo: Repository | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--remove", action="store_true", help="remove the landed and safe worktrees")
    parser.add_argument("--branch", action="append", default=[], help="only this branch (landed; GitHub not read)")
    parser.add_argument("--head", action="append", default=[], help="only the worktree at this head (landed)")
    parser.add_argument("--outputs-root", help="also list the output folders here that no build junction points to")
    options = parser.parse_args(argv)
    repo = repo if repo is not None else Repository()
    try:
        if options.branch or options.head:
            if options.outputs_root is not None:
                parser.error("--outputs-root is for the survey, not with --branch / --head")
            tidy_named(options.branch, options.head, options.remove, sys.stdout, repo)
            return 0
        return survey(repo, options.remove, options.outputs_root)
    except (OSError, RuntimeError, ValueError, subprocess.TimeoutExpired) as error:
        print(f"Worktree cleanup stopped: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    raise SystemExit(main())
