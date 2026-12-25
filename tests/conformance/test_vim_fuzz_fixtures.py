import argparse
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("vim_fuzz", ROOT / "eng/vim-fuzz.py")
vim_fuzz = importlib.util.module_from_spec(spec)
sys.modules["vim_fuzz"] = vim_fuzz
spec.loader.exec_module(vim_fuzz)


class FromFixturesTests(unittest.TestCase):
    """#1745: `--from-fixtures` with a count past the table. Vim and the replayer are stand-ins."""

    def test_every_fixture_reaches_the_replayer(self):
        fixtures = json.loads((ROOT / "tests/vim/fixtures.json").read_text(encoding="utf-8"))
        bare = {f["name"] for f in fixtures if "settings" not in f and vim_fuzz.replayable_window(f)}
        self.assertTrue(bare, "the table keeps a viewport fixture without `settings`")
        sent = []

        def replayed(_replayer, _work, measured):
            sent.extend(measured)
            return {m["name"]: {"status": "ok", "fields": {}, "reason": ""} for m in measured}

        with tempfile.TemporaryDirectory() as out, \
                mock.patch.object(vim_fuzz.ORACLE, "measure", lambda _work, f: {"name": f["name"]}), \
                mock.patch.object(vim_fuzz, "replay", replayed), \
                contextlib.redirect_stdout(io.StringIO()):
            args = argparse.Namespace(out=Path(out), from_fixtures=100000, replay=Path("unused"))
            self.assertEqual(vim_fuzz.from_fixtures(args), 0)
        settings = {m["name"]: m.get("settings") for m in sent}
        self.assertEqual({name: settings[name] for name in bare}, {name: [] for name in bare})


if __name__ == "__main__":
    unittest.main()
