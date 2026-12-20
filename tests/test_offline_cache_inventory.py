#!/usr/bin/env python3
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "tools/ci/inventory-offline-cache.py"


@unittest.skipUnless(shutil.which("dpkg-deb"), "dpkg-deb required for offline fixture archives")
class OfflineCacheInventoryTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.archives = self.root / "archives"
        self.archives.mkdir()
        self.needs = self.root / "required.txt"

    def deb(self, package, architecture, version="1.0", payload="fixture",
            filename=None):
        build = self.root / "package-source"
        (build / "DEBIAN").mkdir(parents=True, exist_ok=True)
        (build / "DEBIAN/control").write_text(
            f"Package: {package}\nVersion: {version}\nArchitecture: {architecture}\n"
            "Maintainer: Fixture <test@example.invalid>\nDescription: Local offline fixture\n"
            "Depends: unstaged-transitive-package\n"
        )
        (build / "file").write_text(payload)
        path = self.archives / (filename or f"{package}_{version}_{architecture}.deb")
        subprocess.run(["dpkg-deb", "--root-owner-group", "--build", build, path],
                       check=True, capture_output=True)
        return path

    def run_inventory(self, *extra, arch="amd64"):
        return subprocess.run(
            [sys.executable, "-B", SCRIPT, "--archives", self.archives,
             "--arch", arch, *extra], capture_output=True, text=True
        )

    def test_reproducible_fingerprints_and_architecture_independent_match(self):
        deb = self.deb("direct-package", "all", "1:2.0")
        sources = self.root / "source"
        sources.mkdir()
        (sources / "crate.tar.gz").write_bytes(b"offline source fixture")
        metadata = self.root / "lists"
        metadata.mkdir()
        (metadata / "trixie_InRelease").write_text("fixture, not an authenticated index")
        self.needs.write_text("# explicitly required\ndirect-package=1:2.0\n")
        args = ("--source-cache", sources, "--apt-metadata", metadata, "--require", self.needs)
        result = self.run_inventory(*args, arch="arm64")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, self.run_inventory(*args, arch="arm64").stdout)
        inv = json.loads(result.stdout)
        self.assertFalse(inv["signature_trust_verified"])
        self.assertFalse(inv["dependency_closure_verified"])
        self.assertEqual(inv["missing_direct_packages"], [])
        self.assertEqual(inv["archives"][0]["sha256"], hashlib.sha256(deb.read_bytes()).hexdigest())
        self.assertEqual(inv["sources"][0]["path"], "crate.tar.gz")
        self.assertEqual(inv["apt_metadata"][0]["path"], "trixie_InRelease")

    def test_wrong_version_architecture_and_symlink_not_counted(self):
        self.deb("direct-package", "amd64", version="1.0")
        self.deb("other-platform", "arm64")
        external = self.root / "external.deb"
        external.write_bytes(b"must not be read")
        (self.archives / "alias.deb").symlink_to(external)
        self.needs.write_text("direct-package=2.0\nother-platform\n")
        result = self.run_inventory("--require", self.needs)
        self.assertEqual(result.returncode, 1)
        inv = json.loads(result.stdout)
        self.assertEqual(inv["missing_direct_packages"], ["direct-package=2.0", "other-platform"])
        self.assertIn("archives/alias.deb", inv["skipped"])
        self.assertFalse(inv["errors"])

    def test_conflicting_identity_fails_even_when_direct_set_unchecked(self):
        self.deb("direct-package", "amd64", payload="one")
        self.deb("direct-package", "amd64", payload="two", filename="copy.deb")
        result = self.run_inventory()
        self.assertEqual(result.returncode, 1)
        inv = json.loads(result.stdout)
        self.assertFalse(inv["direct_requirements_checked"])
        self.assertIn("Conflicting bytes for direct-package=1.0 (amd64)", inv["errors"])


if __name__ == "__main__":
    unittest.main()
