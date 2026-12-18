"""The clang-tidy shards cover CMake's tidy lines exactly once and fail closed (ADR 0136 addendum, #2393)."""

import contextlib
import hashlib
import importlib.util
import io
import subprocess
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("tidy_shards", ROOT / "eng/tidy-shards.py")
assert spec is not None and spec.loader is not None
tidy_shards = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tidy_shards)

TIDY = 'C:/LLVM/bin/clang-tidy.exe;--config-file=D:/a/nib/.clang-tidy;--extra-arg=/clang:-std=c++23;' \
       '--extra-arg=/EHsc;--extra-arg-before=--driver-mode=cl'


def edge(source: str, target: str = "nenenib_core", tidy: str = TIDY) -> str:
    return (f'C:\\CMake\\bin\\cmake.exe -E __run_co_compile --tidy="{tidy}" --source=D:\\a\\nib\\{source} -- '
            f'C:\\LLVM\\bin\\clang-cl.exe /nologo -TP /W4 /WX /FoCMakeFiles\\{target}.dir\\{source}.obj '
            f'-c -- D:\\a\\nib\\{source}')


SOURCES = ["src\\core\\A.cpp", "src\\core\\B.cpp", "src\\application\\C.cpp", "tests\\unit\\D.cpp",
           "tests\\unit\\E.cpp", "tests\\adapters\\F.cpp", "tests\\build\\G.cpp"]
COMMANDS = "\n".join(
    [edge(source) for source in SOURCES]
    + [edge("tests\\adapters\\F.cpp", "nib_folder_tests"),  # the same source in another target stays a line
       "C:\\LLVM\\bin\\clang-cl.exe /nologo -TC /W4 /WX -c -- D:\\a\\nib\\third_party\\md4c\\md4c.c",
       "C:\\CMake\\bin\\cmake.exe -E vs_link_exe --intdir=x -- lld-link.exe /out:nib_tests.exe"])


class TidyLinesTests(unittest.TestCase):
    def test_reads_every_co_compile_line_and_nothing_else(self):
        lines = tidy_shards.tidy_lines(COMMANDS)
        self.assertEqual(8, len(lines))
        self.assertEqual("C:/LLVM/bin/clang-tidy.exe", lines[0].tidy[0])
        self.assertEqual("--extra-arg-before=--driver-mode=cl", lines[0].tidy[-1])
        self.assertEqual("D:\\a\\nib\\src\\core\\A.cpp", lines[0].source)

    def test_command_is_cmake_handle_tidy_form(self):
        line = tidy_shards.tidy_lines(edge("src\\core\\A.cpp"))[0]
        self.assertTrue(line.command().startswith("C:/LLVM/bin/clang-tidy.exe --config-file=D:/a/nib/.clang-tidy "))
        self.assertIn(" D:\\a\\nib\\src\\core\\A.cpp -- C:\\LLVM\\bin\\clang-cl.exe /nologo -TP", line.command())
        self.assertTrue(line.command().endswith("-c -- D:\\a\\nib\\src\\core\\A.cpp"))

    def test_shards_cover_every_line_once(self):
        lines = tidy_shards.tidy_lines(COMMANDS)
        for count in (1, 2, 3, 4, 9):
            taken = [line.edge for shard in range(count) for line in tidy_shards.shard_lines(lines, shard, count)]
            self.assertEqual(len(lines), len(taken))
            self.assertEqual(sorted(line.edge for line in lines), sorted(taken))

    def test_shards_do_not_depend_on_the_order_ninja_printed(self):
        forward = tidy_shards.tidy_lines(COMMANDS)
        backward = tidy_shards.tidy_lines("\n".join(reversed(COMMANDS.splitlines())))
        for shard in range(3):
            self.assertEqual([line.edge for line in tidy_shards.shard_lines(forward, shard, 3)],
                             [line.edge for line in tidy_shards.shard_lines(backward, shard, 3)])

    def test_quoted_tidy_path_with_spaces_round_trips(self):
        tidy = "C:/Program Files (x86)/Microsoft Visual Studio/VC/Tools/Llvm/bin/clang-tidy.exe;" \
               "--config-file=D:/a/nib/.clang-tidy;--extra-arg=/EHsc"
        line = tidy_shards.tidy_lines(edge("src\\core\\A.cpp", tidy=tidy))[0]
        self.assertEqual(tuple(tidy.split(";")), line.tidy)
        self.assertTrue(line.command().startswith(
            '"C:/Program Files (x86)/Microsoft Visual Studio/VC/Tools/Llvm/bin/clang-tidy.exe" --config-file='))

    def test_digest_is_of_all_sorted_lines_in_any_order(self):
        forward = tidy_shards.tidy_lines(COMMANDS)
        backward = tidy_shards.tidy_lines("\n".join(reversed(COMMANDS.splitlines())))
        expected = hashlib.sha256("\n".join(sorted(line.edge for line in forward)).encode("utf-8")).hexdigest()
        self.assertEqual(expected, tidy_shards.lines_digest(forward))
        self.assertEqual(expected, tidy_shards.lines_digest(backward))
        self.assertNotEqual(expected, tidy_shards.lines_digest(forward[1:]))

    def test_no_tidy_lines_fails(self):
        without_tidy = "C:\\LLVM\\bin\\clang-cl.exe /nologo -TP -c -- D:\\a\\nib\\src\\core\\A.cpp\n"
        for commands in ("", without_tidy):
            with self.assertRaises(tidy_shards.TidyLinesUnreadable):
                tidy_shards.tidy_lines(commands)

    def test_unreadable_co_compile_line_fails(self):
        shapes = [edge("src\\core\\A.cpp").replace("--tidy=", "--clang-tidy="),
                  edge("src\\core\\A.cpp").replace("--source=", "--file="),
                  edge("src\\core\\A.cpp").split(" -- ")[0],
                  edge("src\\core\\A.cpp").split(" -- ")[0] + " -- ",
                  edge("src\\core\\A.cpp", tidy="")]
        for shape in shapes:
            with self.subTest(shape=shape), self.assertRaises(tidy_shards.TidyLinesUnreadable):
                tidy_shards.tidy_lines(COMMANDS + "\n" + shape)

    def test_shard_outside_the_count_fails(self):
        lines = tidy_shards.tidy_lines(COMMANDS)
        for shard, count in ((3, 3), (-1, 3), (0, 0)):
            with self.assertRaises(ValueError):
                tidy_shards.shard_lines(lines, shard, count)


class RunShardTests(unittest.TestCase):
    def run_with_fake_tidy(self, sources: list[str]) -> tuple[int, str]:
        with tempfile.TemporaryDirectory() as folder:
            # A folder with spaces and parentheses: the quoted --tidy list reaches the process intact.
            fake = Path(folder) / "Program Files (x86)" / "fake_tidy.py"
            fake.parent.mkdir()
            fake.write_text("import sys\nprint('checked', sys.argv[1])\n"
                            "sys.exit(1 if 'Bad' in sys.argv[1] else 0)\n", encoding="utf-8")
            tidy = f"{sys.executable};{fake}"
            commands = "\n".join(edge(source, tidy=tidy) for source in sources)
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                code = tidy_shards.run_shard(commands, folder, 0, 1, 2)
            return code, output.getvalue()

    def test_clean_lines_pass_and_report_the_counts(self):
        code, output = self.run_with_fake_tidy(["src\\core\\A.cpp", "src\\core\\B.cpp"])
        self.assertEqual(0, code)
        self.assertRegex(output, r"clang-tidy lines: 2 in all \(sha256 [0-9a-f]{64}\); shard 0 of 1: 2")
        self.assertIn("checked D:\\a\\nib\\src\\core\\A.cpp", output)

    def test_a_failing_tidy_fails_the_shard(self):
        code, output = self.run_with_fake_tidy(["src\\core\\A.cpp", "src\\core\\Bad.cpp"])
        self.assertEqual(1, code)
        self.assertIn("clang-tidy failed (1): D:\\a\\nib\\src\\core\\Bad.cpp", output)
        self.assertIn("2 lines, 1 failed", output)


class MainExitTests(unittest.TestCase):
    def main_with(self, commands_of) -> tuple[int, str]:
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(io.StringIO()):
            code = tidy_shards.main(["--build-dir", ".", "--shard", "0", "--count", "3"], commands_of)
        return code, errors.getvalue()

    def test_ninja_failing_fails(self):
        def failing(build_dir: str) -> str:
            raise subprocess.CalledProcessError(1, ["ninja", "-C", build_dir, "-t", "commands"])
        code, errors = self.main_with(failing)
        self.assertEqual(2, code)
        self.assertIn("CalledProcessError", errors)

    def test_ninja_missing_fails(self):
        def missing(build_dir: str) -> str:
            raise FileNotFoundError(2, "ninja was not found", build_dir)
        self.assertEqual(2, self.main_with(missing)[0])

    def test_unreadable_lines_fail(self):
        code, errors = self.main_with(lambda build_dir: "cmake -E __run_co_compile --source=a.cpp -- clang-cl a.cpp")
        self.assertEqual(2, code)
        self.assertIn("TidyLinesUnreadable", errors)

    def test_tidy_that_cannot_start_fails(self):
        tidy = "D:/no/such/folder/clang-tidy-missing.exe;--extra-arg=/EHsc"
        self.assertEqual(2, self.main_with(lambda build_dir: edge("src\\core\\A.cpp", tidy=tidy))[0])

    def test_worker_exception_fails(self):
        with mock.patch.object(tidy_shards, "run_line", side_effect=RuntimeError("worker broke")):
            code, errors = self.main_with(lambda build_dir: COMMANDS)
        self.assertEqual(2, code)
        self.assertIn("worker broke", errors)

    def test_shard_outside_the_count_fails(self):
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(io.StringIO()):
            code = tidy_shards.main(["--build-dir", ".", "--shard", "3", "--count", "3"], lambda build_dir: COMMANDS)
        self.assertEqual(2, code)


if __name__ == "__main__":
    unittest.main()
