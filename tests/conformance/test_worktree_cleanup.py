"""The worktree cleanup (#2408): what counts as landed and safe, and removal in a throwaway repository only."""

import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("worktree_cleanup", ROOT / "eng/worktree-cleanup.py")
CLEANUP = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CLEANUP)
HEAD = "a" * 40
TREE = CLEANUP.Tree(path="D:/w/7-x", head=HEAD, branch="feat/7-x")


class Judgement(unittest.TestCase):
    def test_landed_needs_every_pr_closed_or_merged_and_no_open_pr(self):
        cases = [([{"number": 1, "state": "MERGED"}], None, True),
                 ([{"number": 1, "state": "CLOSED"}], None, True),
                 ([{"number": 1, "state": "MERGED"}, {"number": 2, "state": "OPEN"}], "CLOSED", False),
                 ([], "CLOSED", True), ([], "OPEN", False)]
        for prs, issue, expected in cases:
            with self.subTest(prs=prs, issue=issue):
                self.assertEqual(CLEANUP.landed("feat/7-x", prs, issue).remove, expected)
        self.assertIn("OPEN PR #2", CLEANUP.landed("feat/7-x", cases[2][0], None).reason)
        self.assertFalse(CLEANUP.landed("probe/no-number", [], None).remove)
        self.assertEqual(CLEANUP.issue_number("ci/1753-ci-time-experiment"), 1753)
        self.assertEqual(CLEANUP.issue_number("build/2408"), 2408)

    def test_only_out_build_outputs_and_pycache_may_be_left_untracked(self):
        status = "\0".join(["!! out/", "!! build/", "?? build", "!! build-release/", "!! eng/__pycache__/",
                            " M eng/merge-pr.py", "?? notes.txt", "!! src/a.log", "R  new.py", "old.py", ""])
        self.assertEqual(CLEANUP.leftover(CLEANUP.status_paths(status)),
                         [" M eng/merge-pr.py", "?? notes.txt", "!! src/a.log", "R  new.py"])
        self.assertEqual(CLEANUP.leftover(CLEANUP.status_paths("!! out/\0?? out/x.md\0")), [])

    def test_changes_unreachable_heads_detached_and_locked_trees_are_kept(self):
        cases = {"would lose": (TREE, [" M a.cpp"], ["refs/remotes/origin/feat/7-x"], None),
                 "not reachable": (TREE, [], [], None),
                 "detached": (CLEANUP.Tree("D:/w/p", HEAD, None), [], ["refs/heads/main"], None),
                 "locked": (CLEANUP.Tree("D:/w/l", HEAD, "feat/7-x", locked=True), [], ["r"], None),
                 "missing": (CLEANUP.Tree("D:/w/m", HEAD, "feat/7-x", prunable=True), [], ["r"], None),
                 "junction": (TREE, [], ["refs/heads/main"], "build junction points to X")}
        for reason, (tree, lost, reached, junction) in cases.items():
            with self.subTest(reason=reason):
                verdict = CLEANUP.safety(tree, lost, reached, junction)
                self.assertFalse(verdict.remove)
                self.assertIn(reason.split()[0], verdict.reason)
        self.assertTrue(CLEANUP.safety(TREE, [], ["refs/remotes/origin/feat/7-x"], None).remove)

    def test_build_junction_target_is_read_from_the_junction_and_named_after_the_worktree(self):
        def read(target):
            return CLEANUP.build_target("D:/w/7-x", lambda path: True, lambda path: target)
        self.assertEqual(read("\\\\?\\E:\\out\\7-x"), ("E:\\out\\7-x", None))
        self.assertIsNone(read("E:\\out\\other")[0])
        self.assertIn("not an output named", read("E:\\out\\other")[1])
        self.assertEqual(CLEANUP.build_target("D:/w/7-x", lambda path: False, None), (None, None))


def git(arguments, cwd):
    result = subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid",
                             "-c", "commit.gpgsign=false", "-c", "core.hooksPath=", *arguments],
                            cwd=cwd, capture_output=True, text=True, encoding="utf-8", check=False)
    if result.returncode:
        raise AssertionError(f"git {arguments}: {result.stderr}")
    return result.stdout.strip()


@unittest.skipUnless(sys.platform == "win32", "the build junction is a Windows junction")
class ThrowawayRepository(unittest.TestCase):
    """A real repository under the temporary directory: never the repository these tests live in."""

    def setUp(self):
        self.base = Path(tempfile.mkdtemp(prefix="nib-2408-"))
        self.addCleanup(self.remove_base)
        self.repo = self.base / "repo"
        self.repo.mkdir()
        git(["init", "-q", "-b", "main"], self.repo)
        (self.repo / ".gitignore").write_text("/build/\n/out/\n__pycache__/\n", encoding="utf-8")
        (self.repo / "a.txt").write_text("a\n", encoding="utf-8")
        git(["add", "."], self.repo)
        git(["commit", "-q", "-m", "first"], self.repo)
        self.main = git(["rev-parse", "HEAD"], self.repo)
        self.outputs = self.base / "outputs"
        self.outputs.mkdir()
        self.trees = self.base / "trees"
        self.prs = []

    def remove_base(self):
        for junction in self.base.rglob("build"):
            if os.path.isjunction(junction):
                os.rmdir(junction)
        CLEANUP.remove_output(str(self.base))

    def tree(self, name, branch, pr_state=None, detached=False):
        path = self.trees / name
        if detached:
            git(["worktree", "add", "-q", "--detach", str(path), "main"], self.repo)
        else:
            git(["worktree", "add", "-q", "-b", branch, str(path), "main"], self.repo)
        if pr_state is not None:
            self.prs.append({"number": len(self.prs) + 100, "state": pr_state, "headRefName": branch})
        return path

    def junction(self, path):
        import _winapi
        target = self.outputs / path.name
        target.mkdir()
        (target / "nib.ninja").write_text("x", encoding="utf-8")
        _winapi.CreateJunction(str(target), str(path / "build"))
        return target

    def repository(self):
        def gh(arguments):
            if arguments[:2] == ["pr", "list"]:
                return subprocess.CompletedProcess(arguments, 0, json.dumps(self.prs), "")
            if arguments[:2] == ["issue", "view"]:
                state = "CLOSED" if arguments[2] == "5" else "OPEN"
                return subprocess.CompletedProcess(arguments, 0, json.dumps({"state": state}), "")
            raise AssertionError(arguments)
        return CLEANUP.Repository(git=lambda arguments, cwd=None: CLEANUP.run_git(arguments, cwd or self.repo),
                                  gh=gh, here=str(self.repo), root=str(self.repo))

    def lines(self, text):
        return {Path(row.split("\t")[1]).name: row.split("\t") for row in text.splitlines()}

    def test_survey_lists_and_remove_takes_only_landed_safe_trees_with_their_output(self):
        landed = self.tree("1-done", "feat/1-done", "MERGED")
        (landed / "out").mkdir()
        (landed / "out" / "done-1.md").write_text("report", encoding="utf-8")
        (landed / "__pycache__").mkdir()
        target = self.junction(landed)
        dirty = self.tree("2-dirty", "feat/2-dirty", "MERGED")
        (dirty / "a.txt").write_text("changed\n", encoding="utf-8")
        stray = self.tree("3-stray", "feat/3-stray", "CLOSED")
        (stray / "notes.txt").write_text("keep me", encoding="utf-8")
        unreached = self.tree("4-ahead", "feat/4-ahead", "MERGED")
        (unreached / "b.txt").write_text("b\n", encoding="utf-8")
        git(["add", "b.txt"], unreached)
        git(["commit", "-q", "-m", "only here"], unreached)
        open_pr = self.tree("6-open", "feat/6-open", "MERGED")
        self.prs.append({"number": 99, "state": "OPEN", "headRefName": "feat/6-open"})
        issue_closed = self.tree("5-nopr", "feat/5-nopr")
        detached = self.tree("probe", None, detached=True)
        orphan = self.outputs / "gone"
        orphan.mkdir()
        listed = io.StringIO()
        self.assertEqual(CLEANUP.survey(self.repository(), False, str(self.outputs), listed), 0)
        rows = self.lines(listed.getvalue())
        self.assertEqual({name: row[0] for name, row in rows.items()},
                         {"repo": "KEEP", "1-done": "REMOVABLE", "2-dirty": "KEEP", "3-stray": "KEEP",
                          "4-ahead": "KEEP", "6-open": "KEEP", "5-nopr": "REMOVABLE", "probe": "KEEP",
                          "gone": "ORPHAN"})
        self.assertIn("a.txt", rows["2-dirty"][3])
        self.assertIn("notes.txt", rows["3-stray"][3])
        self.assertIn("not reachable", rows["4-ahead"][3])
        self.assertIn("OPEN PR #99", rows["6-open"][3])
        self.assertIn("detached", rows["probe"][3])
        self.assertTrue(landed.exists() and target.exists(), "the survey changes nothing")
        removed = io.StringIO()
        CLEANUP.survey(self.repository(), True, None, removed)
        rows = self.lines(removed.getvalue())
        self.assertEqual(rows["1-done"][0], "REMOVED")
        self.assertIn(str(target), rows["1-done"][3])
        self.assertFalse(landed.exists() or target.exists() or issue_closed.exists())
        for kept in (dirty, stray, unreached, open_pr, detached, orphan):
            self.assertTrue(kept.exists(), kept)
        self.assertTrue((stray / "notes.txt").exists())
        self.assertIn("feat/1-done", git(["branch", "--list", "feat/1-done"], self.repo), "branches are kept")

    def test_named_cleanup_touches_only_the_named_trees_and_never_reads_github(self):
        named = self.tree("7-named", "feat/7-named")
        by_head = self.tree("8-head", "feat/8-head")
        (by_head / "d.txt").write_text("d\n", encoding="utf-8")
        git(["add", "d.txt"], by_head)
        git(["commit", "-q", "-m", "pushed"], by_head)
        head = git(["rev-parse", "HEAD"], by_head)
        git(["update-ref", "refs/remotes/origin/feat/8-head", head], self.repo)
        other = self.tree("9-other", "feat/9-other", "MERGED")
        repo = self.repository()
        repo.gh = None
        out = io.StringIO()
        removed = CLEANUP.tidy_named(["feat/7-named", "feat/none"], [head], True, out, repo)
        self.assertEqual(sorted(Path(path).name for path in removed), ["7-named", "8-head"])
        self.assertFalse(named.exists() or by_head.exists())
        self.assertTrue(other.exists(), "a landed tree that was not named is left for the survey")
        self.assertIn("NONE\tfeat/none", out.getvalue())

    def test_named_cleanup_still_keeps_a_tree_with_changes_or_an_unpushed_commit(self):
        dirty = self.tree("10-dirty", "feat/10-dirty")
        (dirty / "a.txt").write_text("changed\n", encoding="utf-8")
        ahead = self.tree("11-ahead", "feat/11-ahead")
        (ahead / "c.txt").write_text("c\n", encoding="utf-8")
        git(["add", "c.txt"], ahead)
        git(["commit", "-q", "-m", "unpushed"], ahead)
        out = io.StringIO()
        removed = CLEANUP.tidy_named(["feat/10-dirty", "feat/11-ahead"], [], True, out, self.repository())
        self.assertEqual(removed, [])
        self.assertTrue(dirty.exists() and ahead.exists())
        self.assertEqual([row.split("\t")[0] for row in out.getvalue().splitlines()], ["KEEP", "KEEP"])

    def test_cli_without_remove_changes_nothing(self):
        landed = self.tree("12-done", "feat/12-done", "MERGED")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(CLEANUP.main(["--branch", "feat/12-done"], self.repository()), 0)
        self.assertIn("REMOVABLE", out.getvalue())
        self.assertTrue(landed.exists())


if __name__ == "__main__":
    unittest.main()
