#!/usr/bin/env python3
"""Terminal preference tests with disposable config, app entries and argv stubs."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


LAUNCHER = (Path(__file__).resolve().parents[1] /
            "os/nexiloop/branding/bin/nexiloop-open-terminal")


class TerminalSelectorTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.home = self.root / "home"
        self.config = self.root / "custom config"
        self.data = self.root / "user data"
        self.system_one = self.root / "system 1"
        self.system_two = self.root / "system 2"
        self.working = self.root / "folder to open"
        for directory in (self.home, self.config, self.working):
            directory.mkdir()
        self.env = os.environ | {
            "HOME": str(self.home),
            "XDG_CONFIG_HOME": str(self.config),
            "XDG_DATA_HOME": str(self.data),
            "XDG_DATA_DIRS": f"{self.system_one}:{self.system_two}",
        }

    def desktop(self, name, *, data=None, command_args="", extra="", categories="TerminalEmulator;"):
        directory = (data or self.data) / "applications"
        directory.mkdir(parents=True, exist_ok=True)
        binary = directory / (name + " executable")
        binary.write_text(f"#!{sys.executable}\n"
                          "import json, os, pathlib, sys\n"
                          "print(json.dumps({'exe': pathlib.Path(sys.argv[0]).name, "
                          "'args': sys.argv[1:], 'cwd': os.getcwd()}))\n")
        binary.chmod(0o755)
        (directory / f"{name}.desktop").write_text(
            f'[Desktop Entry]\nType=Application\nName=Terminal Fixture\n'
            f'Exec="{binary}" {command_args}\nCategories={categories}\n{extra}'
        )

    def canonical(self, text, directory=None):
        parent = directory or self.config
        parent.mkdir(parents=True, exist_ok=True)
        (parent / "xdg-terminals.list").write_text(text)

    def legacy(self, text):
        path = self.config / "nexiloop/default-apps.conf"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)

    def run_launcher(self, *args):
        return subprocess.run([str(LAUNCHER), *args], env=self.env, cwd=self.working,
                              capture_output=True, text=True, check=False, timeout=5)

    def assert_launch(self, expect, *args, expected_args=()):
        result = self.run_launcher(*args)
        self.assertEqual(result.returncode, 0, result.stderr)
        body = json.loads(result.stdout)
        self.assertEqual(body["exe"], expect + " executable")
        self.assertEqual(body["args"], list(expected_args))
        self.assertEqual(body["cwd"], str(self.working))

    def test_canonical_beats_legacy_and_skips_prefix_rows(self):
        for name in ("cutefish-terminal", "nexiloop-terminal", "ignore"):
            self.desktop(name)
        self.legacy("terminal=nexiloop-terminal.desktop\n")
        self.canonical("\n # comment\n -ignore.desktop\n +cutefish-terminal.desktop:NewWindow\n"
                       "nexiloop-terminal.desktop\n")
        self.assert_launch("cutefish-terminal")

    def test_first_usable_entry_and_no_action_exec(self):
        self.desktop("first", extra='[Desktop Action NewWindow]\nExec=/bin/false\n')
        self.desktop("second")
        self.desktop("non-terminal", categories="Office;")
        self.desktop("terminal-required", extra="Terminal=true\n")
        self.desktop("unavailable", extra="TryExec=/nothing/opens/this/terminal\n")
        self.canonical("../malformed.desktop\nmissing.desktop\nnon-terminal.desktop\n"
                       "terminal-required.desktop\nunavailable.desktop\nfirst:NewWindow\nsecond.desktop\n")
        self.assert_launch("first")

    def test_legacy_survives_missing_invalid_and_optional_suffix(self):
        self.desktop("old-terminal", categories="")
        self.canonical("missing.desktop\n")
        self.legacy("browser=other\n terminal = old-terminal \n")
        self.assert_launch("old-terminal")

    def test_legacy_does_not_open_nonterminal_category(self):
        self.desktop("office", categories="Office;")
        self.desktop("cutefish-terminal")
        self.legacy("terminal=office.desktop\n")
        self.assert_launch("cutefish-terminal")

    def test_missing_settings_fall_back_to_agent_then_basic(self):
        self.desktop("cutefish-terminal")
        self.desktop("nexiloop-terminal")
        self.assert_launch("nexiloop-terminal")
        (self.data / "applications/nexiloop-terminal.desktop").unlink()
        self.assert_launch("cutefish-terminal")

    def test_invalid_preference_file_cannot_block_or_use_partial_contents(self):
        self.desktop("nexiloop-terminal")
        self.desktop("cutefish-terminal")
        path = self.config / "xdg-terminals.list"
        os.mkfifo(path)
        self.assert_launch("nexiloop-terminal")
        path.unlink()
        self.canonical("cutefish-terminal.desktop\n" + ("#" * 65536))
        self.assert_launch("nexiloop-terminal")

    def test_effective_config_home_is_absolute(self):
        self.desktop("nexiloop-terminal")
        self.desktop("cutefish-terminal")
        self.canonical("cutefish-terminal\n", self.home / ".config")
        for value in ("relative/path", ""):
            self.env["XDG_CONFIG_HOME"] = value
            with self.subTest(value=value):
                self.assert_launch("cutefish-terminal")
        self.env.pop("XDG_CONFIG_HOME")
        self.assert_launch("cutefish-terminal")

    def test_system_and_user_desktop_search_order(self):
        self.desktop("chosen", data=self.system_one, command_args="system-one")
        self.desktop("chosen", data=self.system_two, command_args="system-two")
        self.canonical("chosen.desktop\n")
        self.assert_launch("chosen", expected_args=("system-one",))
        self.desktop("chosen", command_args="user")
        self.assert_launch("chosen", expected_args=("user",))

    def test_user_hidden_entry_masks_system_copy(self):
        self.desktop("masked", data=self.system_one)
        self.desktop("masked", extra="Hidden=true\n")
        self.desktop("cutefish-terminal")
        self.canonical("masked.desktop\n")
        self.assert_launch("cutefish-terminal")

    def test_broken_exec_is_skipped(self):
        self.desktop("broken", command_args='"unterminated')
        self.desktop("cutefish-terminal")
        self.canonical("broken.desktop\ncutefish-terminal.desktop\n")
        self.assert_launch("cutefish-terminal")

    def test_preserves_quoted_args_field_codes_and_basic_e(self):
        self.desktop("cutefish-terminal", command_args='"desktop argument" %F %%literal')
        self.canonical("cutefish-terminal.desktop\n")
        args = ("-e", "a single argument", "literal $(characters); and $HOME")
        self.assert_launch("cutefish-terminal", *args,
                           expected_args=("desktop argument", "%literal", *args))

    def test_missing_terminal_fails_cleanly(self):
        result = self.run_launcher()
        self.assertEqual(result.returncode, 1)
        self.assertIn("no usable terminal installed", result.stderr)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
