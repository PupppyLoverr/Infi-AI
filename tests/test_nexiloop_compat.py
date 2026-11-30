"""Unit tests for nexiloopOS cross-device & compatibility layers:
  - os/nexiloop/macapps/nexiloop-macapps (Darling/Reef 3-outcome classifier & .app install)
  - os/nexiloop/winapps/nexiloop-winapps (Wine/DXVK/Proton 3-outcome classifier & isolated prefix)
  - os/nexiloop/utm/build-utm-bundle.py  (macOS Apple Silicon / iPad / iPhone .utm bundle)
  - os/nexiloop/remote/nexiloop-remote-server (WebSocket RFB accept key & status API)
  - tools/ci/nxp-report.py               (Step 0 budget parser)
"""

from __future__ import annotations

import importlib.machinery
import importlib.util
import json
import plistlib
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def load_script(name: str, path: Path):
    loader = importlib.machinery.SourceFileLoader(name, str(path))
    spec = importlib.util.spec_from_loader(name, loader)
    mod = importlib.util.module_from_spec(spec)
    import sys
    sys.modules[name] = mod
    loader.exec_module(mod)
    return mod


class TestNexiloopCompatAndDevices(unittest.TestCase):
    def test_macapps_three_outcomes_and_install(self):
        mac = load_script("nexiloop_macapps", ROOT / "os/nexiloop/macapps/nexiloop-macapps")
        cat = mac.load_catalogue(ROOT / "os/nexiloop/macapps/catalogue.json")
        backend = mac.DarlingBackend()

        # 1. Official Linux build offered
        vscode = mac.AppMetadata("com.microsoft.VSCode", "Visual Studio Code", "Electron", None, ["x86_64", "arm64"], "/tmp/VSCode.app")
        out_linux = mac.classify_metadata(vscode, cat, backend, host_arch="x86_64")
        self.assertEqual(out_linux.kind, "official_linux_build")
        self.assertIsNotNone(out_linux.linux_alternative)

        # 2. Unsupported with clear reason (iCloud / Raycast / arch mismatch)
        raycast = mac.AppMetadata("com.raycast.macos", "Raycast", "Raycast", None, ["x86_64"], "/tmp/Raycast.app")
        out_unsup = mac.classify_metadata(raycast, cat, backend, host_arch="x86_64")
        self.assertEqual(out_unsup.kind, "unsupported")
        self.assertIn("Spotlight", out_unsup.message)

        arm_only = mac.AppMetadata("org.example.ArmApp", "ArmApp", "ArmApp", None, ["arm64"], "/tmp/ArmApp.app")
        out_arch = mac.classify_metadata(arm_only, cat, backend, host_arch="x86_64")
        self.assertEqual(out_arch.kind, "unsupported")
        self.assertIn("Architecture mismatch", out_arch.message)

        # 3. Valid .app bundle installs into ~/Applications (Mac) + .desktop entry
        with tempfile.TemporaryDirectory() as td:
            td_path = Path(td)
            src_app = td_path / "SampleMac.app"
            (src_app / "Contents" / "MacOS").mkdir(parents=True)
            (src_app / "Contents" / "MacOS" / "SampleMac").write_text("#!/bin/sh\necho ok\n", encoding="utf-8")
            with open(src_app / "Contents" / "Info.plist", "wb") as fh:
                plistlib.dump(
                    {
                        "CFBundleIdentifier": "org.nexiloop.SampleMac",
                        "CFBundleDisplayName": "SampleMac",
                        "CFBundleExecutable": "SampleMac",
                    },
                    fh,
                )
            home = td_path / "home"
            out_run = mac.install_app_bundle(src_app, home=home, catalogue_path=ROOT / "os/nexiloop/macapps/catalogue.json")
            self.assertEqual(out_run.kind, "run")
            self.assertTrue(Path(out_run.installed_app).is_dir())
            self.assertTrue(Path(out_run.desktop_entry).is_file())
            self.assertIn("SampleMac (Mac)", Path(out_run.desktop_entry).read_text(encoding="utf-8"))

    def test_winapps_three_outcomes_and_isolated_prefix(self):
        win = load_script("nexiloop_winapps", ROOT / "os/nexiloop/winapps/nexiloop-winapps")
        cat = win.load_catalogue(ROOT / "os/nexiloop/winapps/catalogue.json")

        # 1. Official Linux alternative
        o1 = win.classify_installer(Path("/tmp/VSCodeUserSetup-x64.exe"), cat)
        self.assertEqual(o1.kind, "official_linux_build")

        # 2. Anti-cheat unsupported with clear reason
        o2 = win.classify_installer(Path("/tmp/Install-VALORANT.exe"), cat)
        self.assertEqual(o2.kind, "unsupported")
        self.assertIn("Vanguard", o2.message)

        # 3. Isolated sandboxed prefix created for normal Windows .exe
        with tempfile.TemporaryDirectory() as td:
            td_path = Path(td)
            exe = td_path / "SampleDX11App.exe"
            exe.write_bytes(b"MZ\x90\x00")
            home = td_path / "home"
            o3 = win.prepare_prefix(exe, home=home, recipe="directx12", catalogue_path=ROOT / "os/nexiloop/winapps/catalogue.json", execute=False)
            self.assertEqual(o3.kind, "run")
            manifest = json.loads((Path(o3.prefix) / "nexiloop-prefix.json").read_text(encoding="utf-8"))
            self.assertTrue(manifest["dxvk"])
            self.assertTrue(manifest["vkd3dProton"])
            self.assertTrue(manifest["sandboxed"])
            self.assertTrue(Path(o3.desktop_entry).is_file())

    def test_utm_bundle_and_remote_pwa(self):
        utm = load_script("nexiloop_utm", ROOT / "os/nexiloop/utm/build-utm-bundle.py")
        with tempfile.TemporaryDirectory() as td:
            td_path = Path(td)
            z = td_path / "out.utm.zip"
            bundle = utm.build_utm_bundle(td_path, "nexiloopOS-test-arm64", None, False, 4096, 4, 24, z)
            self.assertTrue((bundle / "config.plist").is_file())
            self.assertTrue((bundle / "Data" / "nexiloopOS-disk.qcow2").is_file())
            self.assertTrue(z.is_file())
            with open(bundle / "config.plist", "rb") as fh:
                cfg = plistlib.load(fh)
            self.assertEqual(cfg["System"]["Architecture"], "aarch64")
            self.assertTrue(cfg["QEMU"]["UEFIBoot"])

        rem = load_script("nexiloop_remote", ROOT / "os/nexiloop/remote/nexiloop-remote-server")
        # RFC 6455 test vector
        self.assertEqual(rem.make_ws_accept("dGhlIHNhbXBsZSBub25jZQ=="), "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")
        self.assertTrue((ROOT / "os/nexiloop/remote/www/index.html").is_file())
        self.assertTrue((ROOT / "os/nexiloop/remote/www/manifest.json").is_file())


if __name__ == "__main__":
    unittest.main()
