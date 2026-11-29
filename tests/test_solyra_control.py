import importlib.machinery
import importlib.util
import json
import os
import pathlib
import stat
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT_PATH = REPO_ROOT / "iso" / "airootfs" / "usr" / "local" / "bin" / "solyra-control"


def load_module():
    loader = importlib.machinery.SourceFileLoader("solyra_control", str(SCRIPT_PATH))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


class TestSolyraControl(unittest.TestCase):
    def setUp(self):
        self.mod = load_module()

    def test_lf_shebang_no_crlf(self):
        raw = SCRIPT_PATH.read_bytes()
        self.assertNotIn(b"\r", raw, "solyra-control must use LF line endings")
        self.assertTrue(raw.startswith(b"#!/usr/bin/env python3\n"))

    def test_default_sock_path_never_uses_tmp(self):
        with tempfile.TemporaryDirectory() as home:
            env = {k: v for k, v in os.environ.items() if k != "XDG_RUNTIME_DIR"}
            env["HOME"] = home
            env["USERPROFILE"] = home
            with mock.patch.dict(os.environ, env, clear=True):
                path = self.mod.default_sock_path()
                expected = pathlib.Path(home) / ".cache" / "solyra" / "solyra-control.sock"
                self.assertEqual(pathlib.Path(path), expected)
                self.assertNotEqual(path, "/tmp/solyra-control.sock")
                parent = pathlib.Path(path).parent
                self.assertTrue(parent.is_dir())
                if os.name != "nt":
                    mode = stat.S_IMODE(parent.stat().st_mode)
                    self.assertEqual(mode, 0o700)

    def test_rejects_malformed_geometry(self):
        for bad in ["10,10; rm -rf /", "10x10+0+0", "$(id)", "abc", "10,10 100x-5"]:
            res = self.mod.handle_action("desktop_capture", {"geometry": bad})
            self.assertFalse(res.get("ok", True))
            self.assertIn("invalid geometry", res["error"])

    def test_rejects_malformed_focus_inputs(self):
        self.assertFalse(self.mod.handle_action("desktop_focus", {})["ok"])
        for bad_addr in ["zzzz", "0x123; os.execute('id')", "0x" + "a" * 30]:
            res = self.mod.handle_action("desktop_focus", {"address": bad_addr})
            self.assertFalse(res["ok"])
        for bad_cls in ["foo' .. os.execute('id')", "bad\nclass", "a" * 200]:
            res = self.mod.handle_action("desktop_focus", {"class": bad_cls})
            self.assertFalse(res["ok"])

    def test_focus_uses_hyprland_057_lua_dispatcher(self):
        with mock.patch.object(self.mod, "run_cmd", return_value=(0, "ok", "")) as run_mock:
            res = self.mod.handle_action("desktop_focus", {"address": "deadbeef"})
            self.assertTrue(res["ok"])
            cmd = run_mock.call_args[0][0]
            self.assertEqual(cmd[0:2], ["hyprctl", "dispatch"])
            self.assertEqual(cmd[2], "hl.dsp.focus({ window = 'address:0xdeadbeef' })")

    def test_click_fails_honestly_without_ydotool(self):
        with mock.patch.object(self.mod.shutil, "which", return_value=None):
            res = self.mod.handle_action("desktop_click", {"x": 100, "y": 200})
            self.assertFalse(res["ok"])
            self.assertFalse(res["clicked"])
            self.assertIn("ydotool", res["error"])

    def test_click_succeeds_with_ydotool(self):
        with mock.patch.object(self.mod.shutil, "which", return_value="/usr/bin/ydotool"):
            with mock.patch.object(self.mod, "run_cmd", side_effect=[(0, "", ""), (0, "", "")]) as run_mock:
                res = self.mod.handle_action("desktop_click", {"x": 320, "y": 180})
                self.assertTrue(res["ok"])
                self.assertTrue(res["moved"])
                self.assertTrue(res["clicked"])
                self.assertEqual(run_mock.call_count, 2)
                self.assertEqual(run_mock.call_args_list[1][0][0], ["/usr/bin/ydotool", "click", "0xC0"])

    def test_click_rejects_bad_coordinates(self):
        for bad in [{"x": "abc", "y": 1}, {"x": -5, "y": 10}, {"x": True, "y": 10}, {}]:
            res = self.mod.handle_action("desktop_click", bad)
            self.assertFalse(res["ok"])
            self.assertFalse(res["clicked"])

    def test_mcp_tools_list_roundtrip(self):
        req = json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/list"}) + "\n"
        proc = subprocess.run(
            [sys.executable, str(SCRIPT_PATH), "--mcp"],
            input=req,
            capture_output=True,
            text=True,
            timeout=5,
        )
        self.assertEqual(proc.returncode, 0, proc.stderr)
        reply = json.loads(proc.stdout.strip())
        names = [t["name"] for t in reply["result"]["tools"]]
        self.assertEqual(
            names,
            [
                "desktop_observe",
                "desktop_capture",
                "desktop_type",
                "desktop_click",
                "desktop_focus",
                "desktop_get_appearance",
                "desktop_customize_plan",
                "desktop_customize_apply",
                "desktop_customize_undo",
                "desktop_customize_history",
                "look_schema",
                "look_get",
                "look_set_tokens",
                "look_hide",
                "look_show",
                "look_set_decoration",
                "look_clear_decoration",
                "look_list_skins",
                "look_apply_skin",
                "look_reset",
                "ask_user",
                "agent_desktop_start",
                "agent_desktop_stop",
                "agent_desktop_status",
                "desktop_key",
                "desktop_launch",
            ],
        )

    def _cfg(self, tmp):
        env = dict(os.environ)
        env["XDG_CONFIG_HOME"] = os.path.join(tmp, "cfg")
        env["XDG_DATA_HOME"] = os.path.join(tmp, "data")
        env["XDG_RUNTIME_DIR"] = os.path.join(tmp, "run")
        os.makedirs(env["XDG_RUNTIME_DIR"], exist_ok=True)
        return env

    def _call(self, env, name, args):
        req = json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": name, "arguments": args}}) + "\n"
        proc = subprocess.run([sys.executable, str(SCRIPT_PATH), "--mcp"], input=req, capture_output=True, text=True, timeout=20, env=env)
        reply = json.loads(proc.stdout.strip().splitlines()[0])
        return json.loads(reply["result"]["content"][0]["text"])

    def test_look_tokens_hidden_and_critical(self):
        with tempfile.TemporaryDirectory() as tmp:
            env = self._cfg(tmp)
            r = self._call(env, "look_set_tokens", {"surface": "notch", "tokens": {"tint": "#ff112233"}, "actor": "user"})
            self.assertTrue(r["ok"], r)
            r = self._call(env, "look_set_tokens", {"surface": "notch", "tokens": {"tint": "red"}, "actor": "user"})
            self.assertFalse(r["ok"])
            r = self._call(env, "look_hide", {"surface": "topBar", "element": "clock", "actor": "agent"})
            self.assertIn("critical", r["error"])
            r = self._call(env, "look_hide", {"surface": "dock", "element": "trash", "actor": "agent"})
            self.assertEqual(r.get("status"), "approval_required")
            r = self._call(env, "look_hide", {"surface": "dock", "element": "trash", "actor": "user"})
            self.assertTrue(r["ok"], r)
            look = json.loads(pathlib.Path(env["XDG_CONFIG_HOME"], "solyra", "look.json").read_text())
            self.assertEqual(look["surfaces"]["notch"]["tint"], "#ff112233")
            self.assertIn("trash", look["hidden"]["dock"])

    def test_decoration_rejects_unsafe_qml(self):
        with tempfile.TemporaryDirectory() as tmp:
            env = self._cfg(tmp)
            r = self._call(env, "look_set_decoration", {"surface": "notch", "qml": "import QtQuick\nimport Quickshell.Io\nItem {}", "actor": "user"})
            self.assertFalse(r["ok"])
            r = self._call(env, "look_set_decoration", {"surface": "notch", "qml": "import QtQuick\nItem { Component.onCompleted: Qt.openUrlExternally('x') }", "actor": "user"})
            self.assertFalse(r["ok"])

    def test_forest_skin_apply_and_undo(self):
        with tempfile.TemporaryDirectory() as tmp:
            env = self._cfg(tmp)
            skins = pathlib.Path(env["XDG_CONFIG_HOME"], "solyra", "skins")
            skins.mkdir(parents=True)
            import shutil
            shutil.copytree(REPO_ROOT / "iso" / "airootfs" / "usr" / "share" / "solyra" / "skins" / "forest", skins / "forest")
            r = self._call(env, "look_apply_skin", {"name": "forest", "surfaces": ["notch"], "actor": "user"})
            self.assertTrue(r["ok"], r)
            decor = pathlib.Path(env["XDG_CONFIG_HOME"], "solyra", "decor")
            self.assertEqual(sorted(p.name for p in decor.iterdir()), ["notch.qml"])
            r = self._call(env, "desktop_customize_undo", {"actor": "user"})
            self.assertTrue(r["ok"], r)
            self.assertEqual(list(decor.iterdir()), [])

    def test_policy_blocks_shared_control(self):
        with tempfile.TemporaryDirectory() as tmp:
            env = self._cfg(tmp)
            pol = pathlib.Path(env["XDG_CONFIG_HOME"], "solyra", "agent-policy.json")
            pol.parent.mkdir(parents=True)
            pol.write_text(json.dumps({"allowDesktopControl": False}))
            r = self._call(env, "desktop_type", {"text": "x"})
            self.assertFalse(r["ok"])
            self.assertIn("not allowed", r["error"])


if __name__ == "__main__":
    unittest.main()
