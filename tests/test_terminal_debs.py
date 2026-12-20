#!/usr/bin/env python3
"""Synthetic DEB and maintainer-script checks in a disposable dpkg root."""
import contextlib
import importlib.util
import io
import json
import os
import shlex
import shutil
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("manifest", ROOT / "tools/ci/manifest.py")
manifest = importlib.util.module_from_spec(spec)
spec.loader.exec_module(manifest)
SHA = "a" * 40
ARCH = "amd64"


class TerminalDebTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.out = self.root / "out"
        self.out.mkdir()
        self.manifest = self.out / f"manifest-{ARCH}.json"

    def deb(self, name, paths=(), version="1.0", arch=ARCH, extra_control="", desktop_exec="nexiloop-terminal"):
        tree = self.root / f"deb-{len(list(self.root.iterdir()))}"
        control = tree / "DEBIAN/control"
        control.parent.mkdir(parents=True)
        control.write_text(
            f"Package: {name}\nVersion: {version}\nArchitecture: {arch}\n"
            "Maintainer: Test <test@example.invalid>\nDescription: Synthetic fixture\n"
            + extra_control
        )
        for path in paths:
            file = tree / path
            file.parent.mkdir(parents=True, exist_ok=True)
            if path.endswith(".desktop"):
                file.write_text(f"[Desktop Entry]\nType=Application\nName=Fixture\nExec={desktop_exec}\n")
            else:
                file.write_text("fixture\n")
            if path.startswith("usr/bin/"):
                file.chmod(0o755)
        dest = self.out / f"{name}_{version}_{arch}.deb"
        subprocess.run(["dpkg-deb", "--root-owner-group", "-b", tree, dest],
                       check=True, stdout=subprocess.DEVNULL)
        return dest

    def package_set(self, agent_paths=None, omit_agent=False, agent_exec="nexiloop-terminal"):
        for name in sorted(manifest.REQUIRED_PACKAGES):
            if omit_agent and name == "nexiloop-terminal-agent":
                continue
            paths = manifest.TERMINAL_PAYLOADS.get(name, ())
            if agent_paths is not None and name == "nexiloop-terminal-agent":
                paths = agent_paths
            self.deb(name, paths, desktop_exec=agent_exec)
        with contextlib.redirect_stdout(io.StringIO()):
            manifest.emit(str(self.out), SHA, ARCH)

    def test_distinct_paths_and_manifest(self):
        self.package_set()
        with contextlib.redirect_stdout(io.StringIO()):
            manifest.verify(str(self.manifest), SHA)

    def test_missing_rust_terminal_is_not_a_valid_iso_input(self):
        self.package_set(omit_agent=True)
        with self.assertRaisesRegex(SystemExit, "required packages missing.*nexiloop-terminal-agent"):
            manifest.verify(str(self.manifest), SHA)

    def test_wrong_payload_cannot_masquerade_as_rust_terminal(self):
        self.package_set(agent_paths=("usr/bin/cutefish-terminal",))
        with self.assertRaisesRegex(SystemExit, "another terminal's file"):
            manifest.verify(str(self.manifest), SHA)

    def test_missing_rust_launcher_is_rejected(self):
        self.package_set(agent_paths=("usr/bin/nexiloop-terminal",))
        with self.assertRaisesRegex(SystemExit, "missing usable files.*nexiloop-terminal.desktop"):
            manifest.verify(str(self.manifest), SHA)

    def test_rust_launcher_must_start_the_rust_terminal(self):
        self.package_set(agent_exec="cutefish-terminal")
        with self.assertRaisesRegex(SystemExit, "desktop entry targets a different program"):
            manifest.verify(str(self.manifest), SHA)

    def test_manifest_cannot_relabel_archive_metadata(self):
        self.package_set()
        data = json.loads(self.manifest.read_text())
        basic = next(p for p in data["packages"] if p["package"] == "nexiloop-terminal")
        basic["version"] = "2.0"
        self.manifest.write_text(json.dumps(data))
        with self.assertRaisesRegex(SystemExit, "metadata does not match"):
            manifest.verify(str(self.manifest), SHA)

    def test_iso_entry_point_rejects_wrong_commit_and_accepts_verified_inputs(self):
        self.package_set()
        cmd = ["bash", str(ROOT / "os/nexiloop/iso/build.sh"), "--verify-inputs", str(self.out)]
        run = lambda sha: subprocess.run(cmd, env=os.environ | {"ARCH": ARCH, "SOURCE_SHA": sha},
                                         capture_output=True, text=True)
        self.assertEqual(run(SHA).returncode, 0)
        stale = run("b" * 40)
        self.assertNotEqual(stale.returncode, 0)
        self.assertIn("SHA mismatch", stale.stderr)
        self.manifest.unlink()
        missing = run(SHA)
        self.assertNotEqual(missing.returncode, 0)
        self.assertIn("Missing same-commit package manifest", missing.stderr)

    def test_basic_packer_does_not_delete_other_outputs(self):
        build = self.root / "build"
        build.mkdir()
        binary = build / "cutefish-terminal"
        binary.write_text("#!/bin/sh\nexit 0\n")
        binary.chmod(0o755)
        earlier = self.deb("nexiloop-terminal", ("usr/bin/cutefish-terminal",))
        agent = self.deb("nexiloop-terminal-agent", manifest.TERMINAL_PAYLOADS["nexiloop-terminal-agent"])
        keep = {p: p.read_bytes() for p in (earlier, agent)}
        result = subprocess.run(["bash", str(ROOT / "ci/pack-terminal.sh")], check=True,
                                env=os.environ | {"BUILD": str(build), "OUT": str(self.out),
                                                  "ARCH": ARCH, "VER": "2.0"},
                                stdout=subprocess.PIPE, text=True)
        self.assertIn("nexiloop-terminal_2.0", result.stdout)
        self.assertEqual({p: p.read_bytes() for p in keep}, keep)

    def test_basic_upgrade_and_removal_keep_agent_terminal_and_restore_stock(self):
        real_divert = shutil.which("dpkg-divert")
        self.assertIsNotNone(real_divert)
        target = self.root / "install-root"
        (target / "var/lib/dpkg").mkdir(parents=True)
        (target / "var/lib/dpkg/status").touch()
        guard_bin = self.root / "guard-bin"
        guard_bin.mkdir()
        guard = guard_bin / "dpkg-divert"
        guard.write_text(
            '#!/bin/sh\nset -eu\n'
            '[ "${DPKG_ROOT:-}" = "$EXPECTED_DPKG_ROOT" ] || exit 91\n'
            f'exec {shlex.quote(real_divert)} --root="$DPKG_ROOT" "$@"\n'
        )
        guard.chmod(0o755)
        env = os.environ | {"EXPECTED_DPKG_ROOT": str(target),
                            "PATH": f"{guard_bin}:{os.environ['PATH']}"}
        namespace = []
        if os.geteuid() != 0:
            unshare = shutil.which("unshare")
            if not unshare or subprocess.run(
                [unshare, "--user", "--map-root-user", "true"],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
            ).returncode != 0:
                self.skipTest("disposable dpkg unpack needs a writable user namespace")
            namespace = [unshare, "--user", "--map-root-user"]
        command = [*namespace, "dpkg", f"--root={target}",
                   f"--log={target / 'dpkg.log'}", "--force-script-chrootless", "--force-depends"]
        def run(*args):
            result = subprocess.run([*command, *map(str, args)], env=env,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        stock = self.deb("cutefish-terminal", ("usr/bin/cutefish-terminal",))
        agent_control = (ROOT / "apps/terminal/debian/control").read_text()
        replaces = next(line for line in agent_control.splitlines() if line.startswith("Replaces: "))
        agent = self.deb("nexiloop-terminal-agent",
                         manifest.TERMINAL_PAYLOADS["nexiloop-terminal-agent"],
                         extra_control=replaces + "\n")
        build = self.root / "basic-build"
        build.mkdir()
        basic_binary = build / "cutefish-terminal"
        for version in ("1.1", "1.2"):
            basic_binary.write_text(f"#!/bin/sh\nprintf '%s\\n' 'basic {version}' \"$@\"\n")
            basic_binary.chmod(0o755)
            subprocess.run(["bash", str(ROOT / "ci/pack-terminal.sh")], check=True,
                           env=os.environ | {"BUILD": str(build), "OUT": str(self.out),
                                             "ARCH": ARCH, "VER": version},
                           stdout=subprocess.DEVNULL)
        basic_old = self.out / f"nexiloop-terminal_1.1_{ARCH}.deb"
        basic_new = self.out / f"nexiloop-terminal_1.2_{ARCH}.deb"
        run("--unpack", stock, basic_old)
        diverted = target / "usr/bin/cutefish-terminal.cutefish"
        self.assertEqual(diverted.read_text(), "fixture\n")
        run("--unpack", agent, basic_new)
        self.assertEqual((target / "usr/bin/nexiloop-terminal").read_text(), "fixture\n")
        basic_program = target / "usr/bin/cutefish-terminal"
        self.assertEqual(subprocess.check_output([basic_program, "-e", "demo"], text=True),
                         "basic 1.2\n-e\ndemo\n")
        run("--remove", "nexiloop-terminal")
        self.assertEqual(basic_program.read_text(), "fixture\n")
        self.assertFalse(diverted.exists())
        self.assertTrue((target / "usr/bin/nexiloop-terminal").is_file())

        # A separately installed historical Rust package could own both Rust
        # paths under Basic's old shared package name. Agent may unpack first.
        run("--remove", "nexiloop-terminal-agent")
        legacy_agent = self.deb("nexiloop-terminal",
                                manifest.TERMINAL_PAYLOADS["nexiloop-terminal-agent"],
                                version="1.0~20261204.1")
        run("--unpack", legacy_agent)
        run("--unpack", agent, basic_new)
        self.assertTrue((target / "usr/bin/nexiloop-terminal").is_file())
        self.assertTrue((target / "usr/share/applications/nexiloop-terminal.desktop").is_file())
        self.assertEqual(subprocess.check_output([basic_program], text=True), "basic 1.2\n")


if __name__ == "__main__":
    unittest.main()
