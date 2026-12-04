"""The Windows and Mac app layers, driven through their real command lines (adapted from H's
tests/test_nexiloop_compat.py, which tested its Python prototypes; Grok's layers are Rust).

Each layer must give one of three answers for any file: it runs, here is the Linux build instead,
or it can't run and why. Installs go to the user's folders and are recorded where Settings reads them.

    cargo build --release -p nexiloop-winapps -p nexiloop-macapps
    python3 -m unittest discover -s os/nexiloop/tests -p 'test_nexiloop_compat.py'

NEXILOOP_COMPAT_BIN names another folder holding both binaries.
"""

from __future__ import annotations

import json
import os
import plistlib
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = Path(os.environ.get("NEXILOOP_COMPAT_BIN", ROOT / "target" / "release"))
WIN = BIN / "nexiloop-winapps"
MAC = BIN / "nexiloop-macapps"


def minimal_pe(machine: int = 0x8664, gui: bool = True) -> bytes:
    """The smallest PE32+ image the layer's parser reads: DOS stub, COFF header and optional header."""
    dos = bytearray(64)
    dos[0:2] = b"MZ"
    struct.pack_into("<I", dos, 0x3C, 64)
    coff = struct.pack("<4sHHIIIHH", b"PE\0\0", machine, 0, 0, 0, 0, 240, 0x22)
    opt = bytearray(240)
    struct.pack_into("<H", opt, 0, 0x20B)
    struct.pack_into("<H", opt, 68, 2 if gui else 3)
    struct.pack_into("<I", opt, 108, 16)
    return bytes(dos) + coff + bytes(opt)


def mac_app(where: Path, name: str, bundle_id: str, cpus: list[int]) -> Path:
    """A .app with an Info.plist and a fat Mach-O header for the given CPU types."""
    app = where / f"{name}.app"
    (app / "Contents" / "MacOS").mkdir(parents=True)
    with open(app / "Contents" / "Info.plist", "wb") as f:
        plistlib.dump(
            {
                "CFBundleIdentifier": bundle_id,
                "CFBundleName": name,
                "CFBundleExecutable": name,
                "CFBundleShortVersionString": "1.0",
                "LSMinimumSystemVersion": "11.0",
            },
            f,
        )
    fat = struct.pack(">II", 0xCAFEBABE, len(cpus))
    for i, cpu in enumerate(cpus):
        fat += struct.pack(">IIIII", cpu, 0, 4096 * (i + 1), 16, 12)
    (app / "Contents" / "MacOS" / name).write_bytes(fat + bytes(4096 * len(cpus)))
    return app


@unittest.skipUnless(WIN.is_file() and MAC.is_file(), f"build the layers first ({BIN})")
class CompatLayers(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = Path(tempfile.mkdtemp(prefix="nexiloop-compat-"))
        self.env = {
            "PATH": "/usr/bin:/bin",  # no wine, reef or darling here
            "HOME": str(self.tmp / "home"),
            "XDG_DATA_HOME": str(self.tmp / "home" / ".local" / "share"),
            "NEXILOOP_REEF_ON_DEMAND": "0",
            "NEXILOOP_WINE_ON_DEMAND": "0",
            "NEXILOOP_WINAPPS_DATA": str(ROOT / "winapps" / "data"),
            "NEXILOOP_MACAPPS_DATA": str(ROOT / "macapps" / "data"),
        }
        (self.tmp / "home").mkdir()

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def run_json(self, *args: str) -> dict:
        out = subprocess.run([*args], env=self.env, capture_output=True, text=True, timeout=60)
        self.assertEqual(out.returncode, 0, out.stderr)
        return json.loads(out.stdout)

    # Windows

    def test_a_windows_installer_with_a_linux_build_offers_it(self):
        exe = self.tmp / "VSCodeUserSetup-x64-1.95.3.exe"
        exe.write_bytes(minimal_pe())
        o = self.run_json(str(WIN), "inspect", str(exe))["outcome"]
        self.assertEqual(o["outcome"], "linux-build", o)
        self.assertIn("Visual Studio Code", json.dumps(o))

    def test_a_windows_program_without_wine_is_unsupported_with_a_reason(self):
        exe = self.tmp / "SomeTool.exe"
        exe.write_bytes(minimal_pe())
        d = self.run_json(str(WIN), "inspect", str(exe))
        self.assertEqual(d["pe"]["machine"], "x86_64")
        self.assertTrue(d["pe"]["gui"])
        self.assertEqual(d["outcome"]["outcome"], "unsupported")
        self.assertIn("Wine", d["outcome"]["reason"])

    def test_arm_only_and_non_programs_are_refused_plainly(self):
        arm = self.tmp / "ArmOnly.exe"
        arm.write_bytes(minimal_pe(machine=0xAA64))
        self.assertIn("arm64", self.run_json(str(WIN), "inspect", str(arm))["outcome"]["reason"])
        text = self.tmp / "readme.exe"
        text.write_text("not a program")
        self.assertIn("not a Windows program", self.run_json(str(WIN), "inspect", str(text))["outcome"]["reason"])

    # Mac

    def test_a_mac_app_installs_into_applications_and_is_recorded(self):
        src = mac_app(self.tmp, "SampleMac", "org.nexiloop.SampleMac", [0x01000007, 0x0100000C])
        out = subprocess.run([str(MAC), "install", str(src)], env=self.env, capture_output=True, text=True, timeout=60)
        self.assertEqual(out.returncode, 0, out.stderr)
        name, path, summary = out.stdout.strip().split("\t")
        self.assertEqual(name, "SampleMac")
        self.assertTrue(Path(path, "Contents", "Info.plist").is_file())
        self.assertTrue(path.startswith(self.env["HOME"]), path)
        self.assertIn("no Mac app runtime", summary)
        listed = self.run_json(str(MAC), "list")
        self.assertIn("org.nexiloop.SampleMac", json.dumps(listed))
        info = self.run_json(str(MAC), "inspect", path)["bundle"]
        self.assertEqual(sorted(info["architectures"]), ["arm64", "x86_64"])

    def test_a_mac_app_with_a_linux_build_offers_it(self):
        src = mac_app(self.tmp, "Visual Studio Code", "com.microsoft.VSCode", [0x01000007])
        o = self.run_json(str(MAC), "inspect", str(src))["outcome"]
        self.assertEqual(o["outcome"], "linux-build", o)

    def test_the_mime_handlers_are_the_layers(self):
        win = (ROOT / "winapps" / "data" / "nexiloop-winapps.desktop").read_text()
        mac = (ROOT / "macapps" / "data" / "nexiloop-macapps-installer.desktop").read_text()
        self.assertIn("application/x-ms-dos-executable", win)
        self.assertIn("nexiloop-winapps run %f", win)
        self.assertIn("application/x-apple-diskimage", mac)
        self.assertIn("nexiloop-macapps install %f", mac)


if __name__ == "__main__":
    unittest.main()
