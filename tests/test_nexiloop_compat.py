"""Compatibility and device tests (H6 from the antigravity branch, adapted to this tree's binaries):
  - nexiloop-macapps / nexiloop-winapps `inspect` on the J15 fixtures (outcome classifier)
  - os/nexiloop/utm/build-utm-bundle.py (UTM bundle layout)
  - os/nexiloop/remote/nexiloop-remote-server (WebSocket accept key; security checks live in
    os/nexiloop/remote/test_remote_server.py)
Binaries come from NEXILOOP_BIN (default .build/compat-target/release); tests needing them skip
when they are missing.
"""
from __future__ import annotations

import importlib.machinery
import importlib.util
import json
import os
import plistlib
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = Path(os.environ.get("NEXILOOP_BIN", ROOT / ".build/compat-target/release"))


def load_script(name: str, path: Path):
    loader = importlib.machinery.SourceFileLoader(name, str(path))
    spec = importlib.util.spec_from_loader(name, loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


def inspect(tool: str, target: Path) -> dict:
    exe = BIN / tool
    if not exe.exists():
        raise unittest.SkipTest(f"{exe} not built")
    with tempfile.TemporaryDirectory() as home:
        out = subprocess.run([str(exe), "inspect", str(target)], capture_output=True, text=True,
                             env={**os.environ, "HOME": home}, timeout=60)
    assert out.returncode == 0, out.stderr
    return json.loads(out.stdout)


class Compat(unittest.TestCase):
    def test_mac_fixture_is_read_and_classified(self):
        d = inspect("nexiloop-macapps", ROOT / "os/nexiloop/macapps/tests/fixtures/NexiloopMacSample.app")
        self.assertEqual(d["bundle"]["id"], "org.nexiloop.sample.hello-mac")
        # A shell script is not a Mac program: refused with a clear reason, never run.
        self.assertEqual(d["outcome"]["outcome"], "unsupported")
        self.assertIn("Mach-O", d["outcome"]["reason"])

    def test_windows_fixture_is_a_gui_pe(self):
        d = inspect("nexiloop-winapps", ROOT / "os/nexiloop/winapps/tests/fixtures/NexiloopWin32Demo.exe")
        self.assertEqual(d["pe"]["machine"], "x86_64")
        self.assertTrue(d["pe"]["gui"])
        self.assertIn(d["outcome"]["outcome"], {"runs", "unsupported", "linux-build"})


class Devices(unittest.TestCase):
    def test_utm_bundle(self):
        utm = load_script("utm", ROOT / "os/nexiloop/utm/build-utm-bundle.py")
        cfg = utm.make_config_plist("nx", "nx.iso", "disk.qcow2", 4096, 4)
        self.assertEqual(cfg["Backend"], "QEMU")
        names = [d["ImageName"] for d in cfg["Drive"]]
        self.assertEqual(names, ["nx.iso", "disk.qcow2"])
        plistlib.dumps(cfg)  # serialisable as UTM expects

    def test_remote_websocket_accept_key(self):
        rs = load_script("remote", ROOT / "os/nexiloop/remote/nexiloop-remote-server")
        # RFC 6455 section 1.3 example.
        self.assertEqual(rs.make_ws_accept("dGhlIHNhbXBsZSBub25jZQ=="), "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")


if __name__ == "__main__":
    unittest.main()
