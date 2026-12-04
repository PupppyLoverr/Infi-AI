#!/usr/bin/env python3
"""Tests for build-utm-bundle.py: python3 os/nexiloop/utm/test_build_utm_bundle.py"""
import importlib.util, plistlib, shutil, subprocess, tempfile, unittest, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("utm", HERE / "build-utm-bundle.py")
utm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(utm)


@unittest.skipUnless(shutil.which("qemu-img"), "needs qemu-img")
class Bundle(unittest.TestCase):
    def test_iso_is_attached_and_the_disk_is_qcow2(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            iso = d / "nexiloop-arm64.iso"
            iso.write_bytes(b"\0" * 4096)
            bundle = utm.build(d / "out", "nx", iso, 2048, 2, 1, False, d / "nx.utm.zip")
            cfg = plistlib.loads((bundle / "config.plist").read_bytes())
            kinds = [(x["ImageType"], x["ImageName"]) for x in cfg["Drive"]]
            self.assertEqual(kinds, [("CD", iso.name), ("Disk", utm.DISK)])
            self.assertTrue((bundle / "Data" / iso.name).is_file())
            self.assertEqual(cfg["System"]["Architecture"], "aarch64")
            self.assertFalse(cfg["QEMU"]["Hypervisor"])  # UTM SE has none
            self.assertEqual(cfg["Display"][0]["Hardware"], "virtio-gpu-pci")
            info = subprocess.run(["qemu-img", "info", str(bundle / "Data" / utm.DISK)],
                                  capture_output=True, text=True, check=True).stdout
            self.assertIn("qcow2", info)
            names = zipfile.ZipFile(d / "nx.utm.zip").namelist()
            self.assertIn("nx.utm/config.plist", names)
            self.assertIn("nx.utm/README-UTM.txt", names)

    def test_mac_bundle_uses_the_hypervisor(self):
        with tempfile.TemporaryDirectory() as d:
            bundle = utm.build(Path(d), "nx", None, 4096, 4, 1, True, None)
            cfg = plistlib.loads((bundle / "config.plist").read_bytes())
            self.assertTrue(cfg["QEMU"]["Hypervisor"])
            self.assertEqual([x["ImageType"] for x in cfg["Drive"]], ["Disk"])
            self.assertIn("add the arm64 ISO", (bundle / "README-UTM.txt").read_text())


if __name__ == "__main__":
    unittest.main()
