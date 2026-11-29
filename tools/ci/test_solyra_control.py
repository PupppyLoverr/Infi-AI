#!/usr/bin/env python3
"""Unit tests for iso/airootfs/usr/local/bin/solyra-control."""
import importlib.machinery
import importlib.util
import io
import json
import os
import stat
import tempfile
import unittest
from unittest import mock

SCRIPT_PATH = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "..", "iso", "airootfs", "usr", "local", "bin", "solyra-control")
)


def load_module():
    loader = importlib.machinery.SourceFileLoader("solyra_control", SCRIPT_PATH)
    spec = importlib.util.spec_from_loader("solyra_control", loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


class TestSolyraControl(unittest.TestCase):
    def setUp(self):
        self.mod = load_module()

    def test_shebang_and_lf(self):
        with open(SCRIPT_PATH, "rb") as fh:
            raw = fh.read()
        self.assertTrue(raw.startswith(b"#!/usr/bin/env python3\n"))
        self.assertNotIn(b"\r", raw)

    def test_socket_path_never_world_tmp(self):
        with tempfile.TemporaryDirectory() as home:
            with mock.patch.dict(os.environ, {"HOME": home, "XDG_RUNTIME_DIR": ""}, clear=False):
                path = self.mod.get_socket_path()
                self.assertTrue(path.startswith(os.path.join(home, ".cache", "solyra-control")))
                mode = stat.S_IMODE(os.stat(os.path.dirname(path)).st_mode)
                self.assertEqual(mode, 0o700)

    def test_geometry_validation(self):
        self.assertEqual(self.mod.validate_geometry("10,20 640x480"), "10,20 640x480")
        self.assertEqual(self.mod.validate_geometry("640x480+10+20"), "10,20 640x480")
        with self.assertRaises(ValueError):
            self.mod.validate_geometry("10,20 640x480; rm -rf /")

    def test_focus_validation_and_lua_dispatch(self):
        res_bad = self.mod.handle_action("desktop_focus", {"address": "abc'; os.execute('id'); --"})
        self.assertFalse(res_bad["ok"])

        with mock.patch.object(self.mod, "run_cmd", return_value=(0, "", "")) as m:
            res = self.mod.handle_action("desktop_focus", {"address": "deadbeef"})
            self.assertTrue(res["ok"])
            m.assert_called_once_with(
                ["hyprctl", "dispatch", "hl.dsp.focus({ window = 'address:0xdeadbeef' })"]
            )

    def test_click_honest_without_ydotool_and_succeeds_with_ydotool(self):
        with mock.patch.object(self.mod, "run_cmd", return_value=(0, "", "")), \
             mock.patch("shutil.which", return_value=None):
            res = self.mod.handle_action("desktop_click", {"x": 100, "y": 200})
            self.assertFalse(res["ok"])
            self.assertTrue(res["moved"])

        with mock.patch.object(self.mod, "run_cmd", return_value=(0, "", "")) as m, \
             mock.patch("shutil.which", return_value="/usr/bin/ydotool"):
            res = self.mod.handle_action("desktop_click", {"x": 100, "y": 200, "button": "right"})
            self.assertTrue(res["ok"])
            self.assertTrue(res["clicked"])
            self.assertEqual(m.call_args_list[-1][0][0], ["ydotool", "click", "0xC1"])

    def test_mcp_initialize_and_tools_list(self):
        inp = (
            json.dumps({"jsonrpc": "2.0", "id": 1, "method": "initialize"}) + "\n"
            + json.dumps({"jsonrpc": "2.0", "id": 2, "method": "tools/list"}) + "\n"
        )
        out = io.StringIO()
        with mock.patch("sys.stdin", io.StringIO(inp)), mock.patch("sys.stdout", out):
            self.mod.serve_mcp()
        lines = [json.loads(x) for x in out.getvalue().strip().splitlines()]
        self.assertEqual(len(lines), 2)
        self.assertEqual(lines[0]["result"]["serverInfo"]["name"], "solyra-control")
        names = {t["name"] for t in lines[1]["result"]["tools"]}
        self.assertEqual(len(names), 9)
        self.assertTrue({"appearance_get", "appearance_set", "appearance_undo", "appearance_reset"}.issubset(names))

    def test_appearance_set_validation_undo_and_reset(self):
        with tempfile.TemporaryDirectory() as home:
            with mock.patch.dict(os.environ, {"HOME": home}, clear=False):
                # Empty undo fails honestly
                self.assertFalse(self.mod.handle_action("appearance_undo", {})["ok"])
                # Reject unknown key
                self.assertFalse(self.mod.handle_action("appearance_set", {"values": {"exec": "rm -rf /"}})["ok"])
                # Reject invalid material enum
                self.assertFalse(self.mod.handle_action("appearance_set", {"values": {"materialMode": "neon"}})["ok"])
                # Reject non-existent wallpaper
                self.assertFalse(self.mod.handle_action("appearance_set", {"values": {"wallpaperPath": "/nonexistent.png"}})["ok"])
                # Apply valid transaction
                res = self.mod.handle_action(
                    "appearance_set",
                    {"values": {"materialMode": "acrylic", "notchMaterial": "frosted", "topBarVisible": False, "glass": 42}},
                )
                self.assertTrue(res["ok"])
                self.assertEqual(res["appearance"]["materialMode"], "acrylic")
                self.assertEqual(res["appearance"]["notchMaterial"], "frosted")
                self.assertFalse(res["appearance"]["topBarVisible"])
                # Second transaction then undo restores first transaction
                res2 = self.mod.handle_action("appearance_set", {"values": {"materialMode": "normal"}})
                self.assertTrue(res2["ok"])
                self.assertEqual(res2["appearance"]["materialMode"], "normal")
                undone = self.mod.handle_action("appearance_undo", {})
                self.assertTrue(undone["ok"])
                self.assertEqual(undone["appearance"]["materialMode"], "acrylic")
                # Reset restores defaults
                reset = self.mod.handle_action("appearance_reset", {})
                self.assertTrue(reset["ok"])
                self.assertEqual(reset["appearance"]["materialMode"], "glass")
                self.assertEqual(reset["appearance"]["notchMaterial"], "normal")


if __name__ == "__main__":
    unittest.main()
