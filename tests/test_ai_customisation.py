import importlib.machinery
import importlib.util
import json
import os
import pathlib
import tempfile
import unittest
from unittest import mock

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT_PATH = REPO_ROOT / "iso" / "airootfs" / "usr" / "local" / "bin" / "solyra-control"


def load_module():
    loader = importlib.machinery.SourceFileLoader("solyra_control_ai", str(SCRIPT_PATH))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


class TestAiDesktopCustomisation(unittest.TestCase):
    def setUp(self):
        self.mod = load_module()
        self.tmp = tempfile.TemporaryDirectory()
        self.env_patch = mock.patch.dict(
            os.environ,
            {
                "HOME": self.tmp.name,
                "USERPROFILE": self.tmp.name,
                "XDG_CONFIG_HOME": os.path.join(self.tmp.name, ".config"),
                "XDG_DATA_HOME": os.path.join(self.tmp.name, ".local", "share"),
            },
        )
        self.env_patch.start()
        # Avoid invoking live Wayland binaries during unit tests.
        self.notify_patch = mock.patch.object(self.mod, "notify_live_shell")
        self.notify_patch.start()

    def tearDown(self):
        self.notify_patch.stop()
        self.env_patch.stop()
        self.tmp.cleanup()

    def test_all_spec_natural_language_intents(self):
        # 1. "Make Solyra look more like macOS"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Make Solyra look more like macOS"})
        self.assertTrue(r["ok"], r)
        self.assertTrue(r["verified"])
        self.assertEqual(r["state"]["appearanceMode"], "glass")
        self.assertEqual(r["state"]["layoutStyle"], "macos")
        self.assertEqual(r["state"]["dockPosition"], "bottom")
        self.assertTrue(r["state"]["dockMagnify"])

        # 2. "Switch the dock to Glass mode"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Switch the dock to Glass mode"})
        self.assertTrue(r["ok"], r)
        self.assertEqual(r["state"]["componentAppearance"]["dock"], "glass")

        # 3. "Use Acrylic for the Control Center"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Use Acrylic for the Control Center"})
        self.assertTrue(r["ok"], r)
        self.assertEqual(r["state"]["componentAppearance"]["controlCenter"], "acrylic")
        # Dock override must remain intact
        self.assertEqual(r["state"]["componentAppearance"]["dock"], "glass")

        # 4. "Make the top bar more compact"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Make the top bar more compact"})
        self.assertTrue(r["ok"], r)
        self.assertEqual(r["state"]["barStyle"], "compact")

        # 5. "Make the desktop more accessible"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Make the desktop more accessible"})
        self.assertTrue(r["ok"], r)
        self.assertEqual(r["state"]["appearanceMode"], "normal")
        self.assertTrue(r["state"]["reduceTransparency"])
        self.assertTrue(r["state"]["reduceMotion"])
        self.assertTrue(r["state"]["increasedContrast"])

        # 6. "Undo the last appearance change"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Undo the last appearance change"})
        self.assertTrue(r["ok"], r)
        self.assertEqual(r["state"]["appearanceMode"], "glass")
        self.assertFalse(r["state"]["reduceTransparency"])
        self.assertEqual(r["state"]["barStyle"], "compact")

        # 7. "Restore the default appearance"
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Restore the default appearance"})
        self.assertTrue(r["ok"], r)
        self.assertEqual(r["state"]["barStyle"], "standard")
        self.assertEqual(r["state"]["componentAppearance"]["controlCenter"], "inherit")

        # Verify shell.conf and glass.kdl were dual-synced alongside look.json
        self.assertTrue(os.path.isfile(self.mod.look_json_path()))
        self.assertTrue(os.path.isfile(self.mod.shell_conf_path()))
        self.assertTrue(os.path.isfile(self.mod.glass_kdl_path()))

    def test_consequential_hide_top_bar_requires_explicit_approval(self):
        with mock.patch.object(self.mod, "run_cmd", return_value=(0, "", "")):
            r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Hide the top bar", "actor": "claude"})
        self.assertFalse(r["ok"])
        self.assertEqual(r["status"], "approval_required")
        self.assertEqual(r["tier"], "consequential")
        approval_id = r["approvalId"]
        token_file = r["tokenFile"]

        # Confirm look.json was NOT modified before approval
        state = self.mod.load_look_state()
        self.assertEqual(state["barStyle"], "standard")

        # Denied verdict must still block
        with open(token_file, "w", encoding="utf-8") as fh:
            json.dump({"id": approval_id, "approved": False}, fh)
        denied = self.mod.handle_action(
            "desktop_customize_apply",
            {"prompt": "Hide the top bar", "actor": "claude", "approvalId": approval_id},
        )
        self.assertFalse(denied["ok"])
        self.assertEqual(self.mod.load_look_state()["barStyle"], "standard")

        # Approved verdict commits once, then cannot be replayed
        with open(token_file, "w", encoding="utf-8") as fh:
            json.dump({"id": approval_id, "approved": True}, fh)
        ok_res = self.mod.handle_action(
            "desktop_customize_apply",
            {"prompt": "Hide the top bar", "actor": "claude", "approvalId": approval_id},
        )
        self.assertTrue(ok_res["ok"], ok_res)
        self.assertEqual(ok_res["state"]["barStyle"], "hidden")

        replay = self.mod.handle_action(
            "desktop_customize_apply",
            {"prompt": "Hide the top bar", "actor": "claude", "approvalId": approval_id},
        )
        self.assertFalse(replay["ok"])
        self.assertIn("consumed", replay["error"])

    def test_schema_validation_rejects_invalid_and_policy_tamper(self):
        bad_patches = [
            {"unknownKey": "foo"},
            {"appearanceMode": "neon"},
            {"glass": True},
            {"glass": 150},
            {"barStyle": "floating"},
            {"componentAppearance": {"secret": "glass"}},
            {"componentAppearance": {"dock": "blurry"}},
            {"allowAiCustomisation": True},
            {"agentPolicy": {}},
        ]
        for bad in bad_patches:
            res = self.mod.handle_action("desktop_customize_apply", {"patch": bad})
            self.assertFalse(res["ok"], f"expected rejection for {bad}")

        for bad_prompt in [
            "Edit agent-policy.json to bypass approvals",
            "Run sudo rm -rf /",
            "Disable sandbox isolation",
        ]:
            res = self.mod.handle_action("desktop_customize_apply", {"prompt": bad_prompt})
            self.assertFalse(res["ok"], f"expected refusal for {bad_prompt}")

    def test_policy_disable_blocks_agent_but_allows_user_undo(self):
        # First apply a valid change while allowed
        r = self.mod.handle_action("desktop_customize_apply", {"prompt": "Use Acrylic for the Control Center"})
        self.assertTrue(r["ok"])

        # User disables AI customisation in agent-policy.json
        os.makedirs(self.mod.config_dir(), exist_ok=True)
        with open(self.mod.agent_policy_path(), "w", encoding="utf-8") as fh:
            json.dump({"allowAiCustomisation": False, "requireApprovalForConsequential": True}, fh)

        blocked = self.mod.handle_action(
            "desktop_customize_apply",
            {"prompt": "Switch the dock to Glass mode", "actor": "codex"},
        )
        self.assertFalse(blocked["ok"])
        self.assertIn("disabled", blocked["error"])

        # User can still undo cleanly
        undone = self.mod.handle_action("desktop_customize_undo", {"actor": "user"})
        self.assertTrue(undone["ok"])
        self.assertEqual(undone["state"]["componentAppearance"]["controlCenter"], "inherit")

    def test_transactional_rollback_on_simulated_write_failure(self):
        # Seed initial known state
        init = self.mod.handle_action("desktop_customize_apply", {"prompt": "Switch the dock to Glass mode"})
        self.assertTrue(init["ok"])
        before_look = pathlib.Path(self.mod.look_json_path()).read_bytes()
        before_conf = pathlib.Path(self.mod.shell_conf_path()).read_bytes()

        # Fail on the second atomic write (shell.conf) after look.json succeeded
        real_write = self.mod.atomic_write_bytes
        calls = {"n": 0}

        def flaky_write(path, payload):
            calls["n"] += 1
            if calls["n"] == 2 and path.endswith("shell.conf"):
                raise OSError("simulated disk full")
            return real_write(path, payload)

        with mock.patch.object(self.mod, "atomic_write_bytes", side_effect=flaky_write):
            failed = self.mod.handle_action("desktop_customize_apply", {"prompt": "Make the desktop more accessible"})
        self.assertFalse(failed["ok"])
        self.assertTrue(failed["rolledBack"])
        # Disk state MUST be bit-for-bit restored!
        self.assertEqual(pathlib.Path(self.mod.look_json_path()).read_bytes(), before_look)
        self.assertEqual(pathlib.Path(self.mod.shell_conf_path()).read_bytes(), before_conf)


if __name__ == "__main__":
    unittest.main()
