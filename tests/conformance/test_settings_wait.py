"""The bounded waits the window tools use for the settings file the product replaces (#1784)."""

from pathlib import Path
import sys
import tempfile
import unittest
import unittest.mock
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "eng"))
import window_driver as driver


class Clock:
    """A fake monotonic clock that sleeping advances, so no test waits for real time."""

    def __init__(self):
        self.now = 0.0

    def monotonic(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


class WaitUntil(unittest.TestCase):
    def test_returns_as_soon_as_the_state_holds(self):
        clock, asked = Clock(), []
        with patch.object(driver.time, "monotonic", clock.monotonic), \
                patch.object(driver.time, "sleep", clock.sleep):
            value = driver.wait_until(lambda: asked.append(1) or len(asked) == 3, 5.0, 0.1)
        self.assertTrue(value)
        self.assertEqual(len(asked), 3)
        self.assertLess(clock.now, 0.5)

    def test_gives_up_after_the_limit_with_the_last_value(self):
        clock = Clock()
        with patch.object(driver.time, "monotonic", clock.monotonic), \
                patch.object(driver.time, "sleep", clock.sleep):
            value = driver.wait_until(lambda: None, 1.0, 0.25)
        self.assertIsNone(value)
        self.assertGreaterEqual(clock.now, 1.0)
        self.assertLess(clock.now, 1.5)

    def test_zero_seconds_asks_once(self):
        asked = []
        driver.wait_until(lambda: asked.append(1), 0.0)
        self.assertEqual(len(asked), 1)


class SettingsReads(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.path = Path(self.directory.name) / "NeNeNib" / driver.SETTINGS_FILE

    def test_path_comes_from_one_name_under_the_profile(self):
        environment = {"LOCALAPPDATA": self.directory.name}
        self.assertEqual(driver.settings_path(environment), self.path)

    def test_missing_file_is_none_after_the_limit_and_not_an_error(self):
        clock = Clock()
        with patch.object(driver.time, "monotonic", clock.monotonic), \
                patch.object(driver.time, "sleep", clock.sleep):
            self.assertIsNone(driver.read_settings_bytes(self.path, 0.5))
            self.assertEqual(driver.settings_fields(self.path, 0.5), {})

    def test_file_that_appears_while_waiting_is_read(self):
        self.path.parent.mkdir()
        clock = Clock()

        def sleep(seconds):
            clock.sleep(seconds)
            self.path.write_text("version=4\nfont_size=14.5\n", encoding="utf-8")
        with patch.object(driver.time, "monotonic", clock.monotonic), \
                patch.object(driver.time, "sleep", sleep):
            self.assertEqual(driver.settings_fields(self.path, 2.0)["font_size"], "14.5")

    def test_await_setting_waits_for_the_value_and_reports_the_last_one_seen(self):
        self.path.parent.mkdir()
        self.path.write_text("font_size=13.5\n", encoding="utf-8")
        clock, writes = Clock(), iter(["font_size=14.5\n"])

        def sleep(seconds):
            clock.sleep(seconds)
            following = next(writes, None)
            if following:
                self.path.write_text(following, encoding="utf-8")
        with patch.object(driver.time, "monotonic", clock.monotonic), \
                patch.object(driver.time, "sleep", sleep):
            self.assertEqual(driver.await_setting(self.path, "font_size", lambda v: v == "14.5"), "14.5")
            self.assertEqual(driver.await_setting(self.path, "font_size", lambda v: v == "40", 0.3), "14.5")

    def test_a_file_replaced_under_the_reader_is_retried(self):
        self.path.parent.mkdir()
        self.path.write_bytes(b"font_size=13.5\n")
        real = Path.read_bytes
        refusals = iter([PermissionError("in use"), FileNotFoundError("gone")])

        def read_bytes(path):
            refusal = next(refusals, None)
            if refusal:
                raise refusal
            return real(path)
        clock = Clock()
        with patch.object(driver.time, "monotonic", clock.monotonic), \
                patch.object(driver.time, "sleep", clock.sleep), \
                patch.object(Path, "read_bytes", read_bytes):
            self.assertEqual(driver.read_settings_bytes(self.path), b"font_size=13.5\n")


class ToolStartSettings(unittest.TestCase):
    """The design seat's ruling of 2026-12-10: a tool starts with the clipboard shared off, and only
    a start that sends no key may go without a settings file (ADR 0051's 2026-12-09 addendum)."""

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.environment = {"LOCALAPPDATA": self.directory.name}
        self.path = driver.settings_path(self.environment)
        self.addCleanup(driver.BARE_WINDOWS.clear)

    def test_an_empty_profile_gets_every_default_with_the_clipboard_off(self):
        driver.prepare_settings(self.environment, False)
        fields = driver.settings_fields(self.path, 0.0)
        self.assertEqual(fields, dict(driver.SETTINGS_DEFAULTS))
        self.assertEqual(fields["clipboard"], "")
        self.assertEqual(fields["version"], "9")
        self.assertEqual(fields["tabstop"], "8")
        # The tool answers the first question of the Vim mode ahead (#2457): its key checks never
        # meet the question a later stage shows.
        self.assertEqual(fields["vim_keys"], "vim")

    def test_a_file_the_caller_wrote_is_kept_when_it_shares_nothing(self):
        driver.write_settings(self.environment, {"features": "minimap"})
        before = self.path.read_bytes()
        driver.prepare_settings(self.environment, False)
        self.assertEqual(self.path.read_bytes(), before)

    def test_a_file_that_shares_the_clipboard_or_says_nothing_is_refused(self):
        self.path.parent.mkdir(parents=True)
        for text in ("version=9\nclipboard=unnamed\n", "version=9\nfont_size=18\n"):
            with self.subTest(text=text):
                self.path.write_text(text, encoding="utf-8")
                with self.assertRaises(AssertionError):
                    driver.prepare_settings(self.environment, False)

    def test_a_tool_start_clears_the_older_versions_then_writes_v9(self):
        # A profile kept from an older tool (out/speed/profile with the v8 of 1.4.0) neither stops
        # the start nor hides under v9 (#2460 review).
        self.path.parent.mkdir(parents=True)
        for name, text in (("settings.v1", "version=1\nfont_size=40\n"),
                           ("settings.v8", "version=8\nclipboard=\n"), ("settings.v8.lock", "")):
            (self.path.parent / name).write_text(text, encoding="utf-8")
        driver.prepare_settings(self.environment, False)
        self.assertEqual(driver.settings_fields(self.path, 0.0), dict(driver.SETTINGS_DEFAULTS))
        self.assertEqual(driver.settings_files(self.environment, "1-8"), [])

    def test_a_tool_start_keeps_the_v9_it_holds_and_clears_the_rest(self):
        driver.write_settings(self.environment, {"features": "minimap"})
        before = self.path.read_bytes()
        older = self.path.parent / "settings.v7"
        older.write_text("version=7\n", encoding="utf-8")
        driver.prepare_settings(self.environment, False)
        self.assertEqual(self.path.read_bytes(), before)
        self.assertFalse(older.exists())

    def test_a_tool_start_over_the_users_own_profile_deletes_nothing(self):
        older = self.path.parent / "settings.v8"
        older.parent.mkdir(parents=True)
        older.write_text("version=8\n", encoding="utf-8")
        with patch.dict(driver.os.environ, {"LOCALAPPDATA": self.directory.name}):
            with self.assertRaises(AssertionError):
                driver.prepare_settings(self.environment, False)
        self.assertTrue(older.exists())

    def test_bare_deletes_the_file_and_writes_nothing(self):
        driver.write_settings(self.environment)
        driver.prepare_settings(self.environment, True)
        self.assertFalse(self.path.exists())
        driver.prepare_settings(self.environment, True)
        self.assertFalse(self.path.exists())

    def test_bare_deletes_every_version_so_no_older_file_is_read(self):
        driver.write_settings(self.environment)
        for name in ("settings.v1", "settings.v8", "settings.v8.lock", "settings.v9.lock"):
            (self.path.parent / name).write_text("version=8\n", encoding="utf-8")
        keep = self.path.parent / "session.v2"
        keep.write_text("version=2\n", encoding="utf-8")
        driver.prepare_settings(self.environment, True)
        self.assertEqual(driver.settings_files(self.environment), [])
        self.assertTrue(keep.exists())

    def test_bare_refuses_the_users_own_profile(self):
        with patch.dict(driver.os.environ, {"LOCALAPPDATA": self.directory.name}):
            with self.assertRaises(AssertionError):
                driver.prepare_settings(self.environment, True)

    def test_legacy_starts_an_older_version_untouched(self):
        older = self.path.parent / "settings.v1"
        older.parent.mkdir(parents=True)
        older.write_text("version=1\nfont_size=40\n", encoding="utf-8")
        driver.prepare_settings(self.environment, False, True)
        self.assertEqual(older.read_text(encoding="utf-8"), "version=1\nfont_size=40\n")
        self.assertFalse(self.path.exists())

    def test_legacy_starts_the_v8_of_1_4_0_untouched(self):
        older = self.path.parent / "settings.v8"
        older.parent.mkdir(parents=True)
        older.write_text("version=8\nclipboard=\n", encoding="utf-8")
        driver.prepare_settings(self.environment, False, True)
        self.assertEqual(older.read_text(encoding="utf-8"), "version=8\nclipboard=\n")
        self.assertFalse(self.path.exists())

    def test_legacy_needs_an_older_version_and_no_v9_and_is_not_bare(self):
        with self.assertRaises(AssertionError):
            driver.prepare_settings(self.environment, False, True)
        older = self.path.parent / "settings.v8"
        older.parent.mkdir(parents=True)
        older.write_text("version=8\n", encoding="utf-8")
        with self.assertRaises(AssertionError):
            driver.prepare_settings(self.environment, True, True)
        driver.write_settings(self.environment)
        with self.assertRaises(AssertionError):
            driver.prepare_settings(self.environment, False, True)

    def test_a_bare_window_takes_no_key_from_any_sending_path(self):
        driver.BARE_WINDOWS.add(42)
        native = unittest.mock.Mock()
        sending = [lambda: driver.press(42, 0x41), lambda: driver.write_text(42, "y"),
                   lambda: driver.type_through_input(42, "y"),
                   lambda: driver.press_through_input(42, 0x41),
                   lambda: driver.send_keys(42, [0x41]),
                   lambda: driver.press_chord(42, driver.VK_CONTROL, 0x41),
                   lambda: driver.press_combination(42, [driver.VK_CONTROL], 0x41),
                   lambda: driver.press_held_down(42, [driver.VK_CONTROL], 0x41, 2),
                   lambda: driver.press_held_repeat(42, [driver.VK_CONTROL], 0x41, 2),
                   lambda: driver.send_key_sequence(42, "yy")]
        with patch.object(driver, "user", native):
            for send in sending:
                with self.assertRaises(AssertionError):
                    send()
        native.PostMessageW.assert_not_called()
        native.SendInput.assert_not_called()

    def test_start_marks_only_the_bare_window(self):
        process = unittest.mock.Mock(pid=200)
        process.poll.return_value = None
        for bare in (False, True):
            with self.subTest(bare=bare), \
                    patch.object(driver.subprocess, "Popen", return_value=process), \
                    patch.object(driver, "prepare_settings") as prepared, \
                    patch.object(driver, "forget_session"), \
                    patch.object(driver, "owned_window", return_value=7 + bare), \
                    patch.object(driver, "rectangle", return_value=[0, 0, 1, 1]):
                driver.start(Path("probe.exe"), self.environment, bare_profile=bare)
                prepared.assert_called_once_with(self.environment, bare, False)
        self.assertEqual(driver.BARE_WINDOWS, {8})


if __name__ == "__main__":
    unittest.main()
