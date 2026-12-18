"""Focused tests of the window driver's environment; no product build, no window (#2373)."""
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).parent))
import window_driver  # noqa: E402


class Started(Exception):
    """Stops start() at the launch, before it waits for a window."""


class ToolHomeTests(unittest.TestCase):
    def launched_environment(self, environment: dict) -> dict:
        seen = {}

        def launch(arguments, env):
            seen.update(env)
            raise Started()

        with patch.object(window_driver, "prepare_settings"), \
                patch.object(window_driver, "forget_session"), \
                patch.object(window_driver.subprocess, "Popen", side_effect=launch):
            with self.assertRaises(Started):
                window_driver.start(Path("NeNeNib.exe"), environment)
        return seen

    def test_start_points_userprofile_at_the_tool_profile(self):
        profile = str(Path("D:/NeNeNib/temp/tool-home-test/profile"))
        environment = dict(os.environ, LOCALAPPDATA=profile, APPDATA=profile)
        launched = self.launched_environment(environment)
        self.assertEqual(launched["USERPROFILE"], profile)
        real = os.environ.get("USERPROFILE")
        if real:
            self.assertNotEqual(os.path.normcase(launched["USERPROFILE"]), os.path.normcase(real))
        self.assertEqual(environment.get("USERPROFILE"), real, "the caller's environment is unchanged")

    def test_the_users_own_profile_keeps_the_users_home(self):
        environment = dict(os.environ)
        self.assertEqual(window_driver.tool_home(environment).get("USERPROFILE"),
                         os.environ.get("USERPROFILE"))


if __name__ == "__main__":
    unittest.main()
