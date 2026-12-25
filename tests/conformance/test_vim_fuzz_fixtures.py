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

    def test_literal_names_are_declared_exactly(self):
        """#2492: a `<name>` the key table lacks is a typo unless LITERAL_NAMES names the fixture."""
        found = {}
        for table in ("fixtures.json", "wrap-fixtures.json"):
            for f in json.loads((ROOT / "tests/vim" / table).read_text(encoding="utf-8")):
                for keys in (f["keys"], f.get("register", {}).get("keys", "")):
                    name = vim_fuzz.unknown_key_name(keys)
                    if name is not None:
                        found[f["name"]] = name
                        self.assertIsNone(vim_fuzz.unknown_key_name(keys.replace(name, " ")),
                                          f"{f['name']}: one literal name per fixture")
        self.assertEqual(found, vim_fuzz.LITERAL_NAMES)

    def test_only_a_declared_name_is_marked_as_text(self):
        name = "insert-ctrl-g-big-u-closing-tag-keys-dot"
        self.assertEqual(vim_fuzz.escaped_keys(name, "i<div>\\<Esc>"), "i\\<div>\\\\<Esc>")
        self.assertEqual(vim_fuzz.unescape(vim_fuzz.escaped_keys(name, "i<div>\\")), "i<div>\\")
        self.assertEqual(vim_fuzz.escaped_keys("another", "i<div><Esc>"), "i<div><Esc>")


if __name__ == "__main__":
    unittest.main()
