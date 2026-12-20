#!/usr/bin/env python3
"""Emit and verify single-SHA Debian package manifests for nexiloopOS CI."""
import configparser
import glob
import hashlib
import json
import os
import shlex
import subprocess
import sys
import tarfile


def deb_fields(path: str) -> dict[str, str]:
    meta = subprocess.check_output(
        ["dpkg-deb", "-f", path, "Package", "Version", "Architecture"], text=True
    )
    return dict(line.split(": ", 1) for line in meta.splitlines() if ": " in line)


TERMINAL_PAYLOADS = {
    "nexiloop-terminal": ("usr/bin/cutefish-terminal",),
    "nexiloop-terminal-agent": (
        "usr/bin/nexiloop-terminal", "usr/share/applications/nexiloop-terminal.desktop"
    ),
}


def verify_terminal_payload(name: str, path: str) -> None:
    expected = TERMINAL_PAYLOADS.get(name)
    if not expected:
        return
    other_files = {f for pkg, paths in TERMINAL_PAYLOADS.items() if pkg != name for f in paths}
    seen = set()
    with subprocess.Popen(["dpkg-deb", "--fsys-tarfile", path], stdout=subprocess.PIPE) as proc:
        assert proc.stdout is not None
        with tarfile.open(fileobj=proc.stdout, mode="r|") as payload:
            for member in payload:
                member_name = member.name.removeprefix("./")
                if member_name in other_files:
                    sys.exit(f"Terminal package {name} contains another terminal's file: {member_name}")
                if member_name not in expected or not member.isfile():
                    continue
                if member_name.startswith("usr/bin/"):
                    if member.mode & 0o111:
                        seen.add(member_name)
                    continue
                desktop = configparser.ConfigParser(interpolation=None)
                file = payload.extractfile(member)
                try:
                    if file is None or member.size > 65536:
                        raise ValueError("missing or oversized desktop entry")
                    desktop.read_string(file.read().decode("utf-8"))
                    argv = shlex.split(desktop["Desktop Entry"]["Exec"])
                    if not argv or argv[0] not in ("nexiloop-terminal", "/usr/bin/nexiloop-terminal"):
                        raise ValueError("desktop entry targets a different program")
                except (configparser.Error, KeyError, UnicodeError, ValueError) as exc:
                    sys.exit(f"Invalid Rust terminal launcher in {path}: {exc}")
                seen.add(member_name)
        if proc.wait():
            sys.exit(f"Cannot read package payload: {path}")
    missing = set(expected) - seen
    if missing:
        sys.exit(f"Terminal package {name} is missing usable files: {', '.join(sorted(missing))}")


def emit(deb_dir: str, sha: str, arch: str) -> None:
    pkgs = []
    for p in sorted(glob.glob(os.path.join(deb_dir, "*.deb"))):
        with open(p, "rb") as fh:
            h = hashlib.file_digest(fh, "sha256").hexdigest()
        fields = deb_fields(p)
        pkgs.append(
            {
                "file": os.path.basename(p),
                "package": fields.get("Package", ""),
                "version": fields.get("Version", ""),
                "arch": fields.get("Architecture", arch),
                "bytes": os.path.getsize(p),
                "sha256": h,
            }
        )
    out = os.path.join(deb_dir, f"manifest-{arch}.json")
    with open(out, "w", encoding="utf-8") as fh:
        json.dump({"source_sha": sha, "arch": arch, "packages": pkgs}, fh, indent=2)
    print(f"Wrote {out} ({len(pkgs)} packages for {sha[:8]})")


REQUIRED_PACKAGES = {
    "cutefish-toolkit",
    "nexiloop-installer",
    "nexiloop-notes",
    "nexiloop-terminal",
    "nexiloop-branding",
    "nexiloop-settingsd",
    "cupertino-settings",
    "nexiloop-macapps",
    "nexiloop-winapps",
    "nexiloop-compositor",
    "nexiloop-filemanager",
    "nexiloop-settings",
    "nexiloop-terminal-agent",
    "nexiloop-hifi",
    "nexiloop-intelligence",
    "nexiloop-window-controls",
    "nexiloop-store",
    "nexiloop-setup-assistant",
}


def verify(manifest_path: str, expected_sha: str) -> None:
    with open(manifest_path, encoding="utf-8") as fh:
        m = json.load(fh)
    if m.get("source_sha") != expected_sha:
        sys.exit(f"SHA mismatch: {m.get('source_sha')} != {expected_sha}")
    directory = os.path.dirname(manifest_path)
    arch = m["arch"]
    if os.path.basename(manifest_path) != f"manifest-{arch}.json":
        sys.exit("Wrong manifest architecture")
    files = {os.path.basename(path) for path in glob.glob(os.path.join(directory, "*.deb"))}
    pkgs = set()
    for package in m["packages"]:
        name, file = package["package"], package["file"]
        if file not in files or name in pkgs or package["arch"] not in (arch, "all"):
            sys.exit(f"Missing, duplicate or wrong-architecture package: {file}")
        files.remove(file)
        pkgs.add(name)
        path = os.path.join(directory, file)
        with open(path, "rb") as fh:
            digest = hashlib.file_digest(fh, "sha256").hexdigest()
        if os.path.getsize(path) != package["bytes"] or digest != package["sha256"]:
            sys.exit(f"Package contents changed: {file}")
        fields = deb_fields(path)
        if (fields.get("Package"), fields.get("Version"), fields.get("Architecture")) != (
            name, package["version"], package["arch"]
        ):
            sys.exit(f"Package metadata does not match manifest: {file}")
        verify_terminal_payload(name, path)
    if files:
        sys.exit(f"Unlisted packages: {', '.join(sorted(files))}")
    missing = sorted(REQUIRED_PACKAGES - pkgs)
    if missing:
        sys.exit(f"required packages missing from manifest: {', '.join(missing)}")
    print(f"Verified {len(pkgs)} packages for exact SHA {expected_sha[:8]}")


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "emit" and len(sys.argv) == 5:
        emit(sys.argv[2], sys.argv[3], sys.argv[4])
    elif cmd == "verify" and len(sys.argv) == 4:
        verify(sys.argv[2], sys.argv[3])
    else:
        sys.exit("usage: manifest.py emit <dir> <sha> <arch> | verify <manifest> <sha>")
