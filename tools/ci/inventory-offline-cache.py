#!/usr/bin/env python3
"""Fingerprint an explicitly staged cache. Do not fetch, trust, or install it."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys


REQ = re.compile(r"([a-z0-9][a-z0-9+.-]+)(?:=([A-Za-z0-9.+:~_-]+))?")
FIELDS = ("Package", "Version", "Architecture")


def requirements(path):
    if path is None:
        return None
    names = {}
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        item = line.partition("#")[0].strip()
        if not item:
            continue
        match = REQ.fullmatch(item)
        if not match:
            raise ValueError(f"Requirements line {number}: expected package or package=version")
        name, version = match.groups()
        if name in names and names[name] != version:
            raise ValueError(f"Requirements line {number}: conflicting requirements for {name}")
        names[name] = version
    if not names:
        raise ValueError("The supplied direct requirements list is empty")
    return names


def deb_metadata(fd):
    # The opened file descriptor fixes the exact inode used for both hash and metadata.
    data = subprocess.run(
        ["dpkg-deb", "--field", f"/proc/self/fd/{fd}", *FIELDS],
        check=True, text=True, encoding="utf-8", capture_output=True, pass_fds=(fd,),
        env={**os.environ, "LC_ALL": "C"},
    )
    fields = dict(line.split(": ", 1) for line in data.stdout.splitlines() if ": " in line)
    if not all(fields.get(key) for key in FIELDS):
        raise ValueError("Debian archive is missing package identity fields")
    return {key.lower(): fields[key] for key in FIELDS}


def fingerprint(path, deb=False):
    # Refuse leaf symlinks and avoid blocking on a non-regular file replaced mid-scan.
    flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK
    with os.fdopen(os.open(path, flags), "rb") as content:
        before = os.fstat(content.fileno())
        if not stat.S_ISREG(before.st_mode):
            raise ValueError("Not a regular file")
        digest = hashlib.file_digest(content, "sha256").hexdigest()
        metadata = deb_metadata(content.fileno()) if deb else {}
        after = os.fstat(content.fileno())
        if (before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (
            after.st_size, after.st_mtime_ns, after.st_ctime_ns
        ):
            raise ValueError("File changed while being read")
    return {"bytes": before.st_size, "sha256": digest, **metadata}


def scan(root, label, errors, skipped, archives=False):
    records = []
    if root is None:
        return records
    if root.is_symlink() or not root.is_dir():
        errors.append(f"{label}: expected an existing non-symlink directory")
        return records

    def inaccessible(exc):
        path = Path(exc.filename or root)
        try:
            path = path.relative_to(root)
        except ValueError:
            path = Path(".")
        errors.append(f"{label}/{path.as_posix()}: {exc.strerror or 'cannot list directory'}")

    for directory, dirs, files in os.walk(root, topdown=True, followlinks=False, onerror=inaccessible):
        base = Path(directory)
        for name in sorted(dirs):
            path = base / name
            if path.is_symlink() or (name in ("partial", "auxfiles") and label != "sources"):
                dirs.remove(name)
                skipped.append(f"{label}/{path.relative_to(root).as_posix()}")
        for name in sorted(files):
            path = base / name
            relative = path.relative_to(root).as_posix()
            if archives and path.suffix != ".deb":
                continue
            if label == "apt_metadata" and name == "lock":
                continue
            if path.is_symlink() or not path.is_file():
                skipped.append(f"{label}/{relative}")
                continue
            try:
                records.append({"path": relative, **fingerprint(path, deb=archives)})
            except subprocess.CalledProcessError:
                errors.append(f"{label}/{relative}: dpkg-deb could not read package metadata")
            except (OSError, ValueError) as exc:
                reason = exc.strerror if isinstance(exc, OSError) else str(exc)
                errors.append(f"{label}/{relative}: {reason or 'cannot read file'}")
    return sorted(records, key=lambda row: row["path"])


def inventory(arch, archives, sources, apt_metadata, required):
    errors, skipped = [], []
    packages = scan(archives, "archives", errors, skipped, archives=True)
    source_records = scan(sources, "sources", errors, skipped)
    metadata = scan(apt_metadata, "apt_metadata", errors, skipped)
    identities = {}
    for row in packages:
        key = tuple(row[key.lower()] for key in FIELDS)
        previous = identities.setdefault(key, row["sha256"])
        if row["sha256"] != previous:
            message = f"Conflicting bytes for {key[0]}={key[1]} ({key[2]})"
            if message not in errors:
                errors.append(message)
    requested = []
    if required is not None:
        for name, version in sorted(required.items()):
            matches = [
                row["path"] for row in packages
                if row["package"] == name and row["architecture"] in (arch, "all")
                and (version is None or row["version"] == version)
            ]
            requested.append({"package": name, "version": version, "matches": matches})
    return {
        "schema": 1, "architecture": arch, "archives": packages,
        "sources": source_records, "apt_metadata": metadata,
        "source_cache_checked": sources is not None, "apt_metadata_checked": apt_metadata is not None,
        "direct_requirements_checked": required is not None, "direct_requirements": requested,
        "missing_direct_packages": [
            row["package"] + ("=" + row["version"] if row["version"] is not None else "")
            for row in requested if not row["matches"]
        ],
        "signature_trust_verified": False, "dependency_closure_verified": False,
        "limitations": (
            "Local fingerprints and explicit direct-package presence only. No signature or index "
            "authentication, dependency resolution, source completeness check, or install performed."
        ),
        "skipped": sorted(skipped), "errors": sorted(errors),
    }


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--arch", choices=("amd64", "arm64"), required=True)
    cli.add_argument("--archives", type=Path, required=True, help="local .deb cache or pool")
    cli.add_argument("--source-cache", type=Path, help="optional local source downloads to fingerprint")
    cli.add_argument("--apt-metadata", type=Path, help="optional index/signature files to fingerprint")
    cli.add_argument("--require", type=Path, help="one package or package=version per line; # comments")
    args = cli.parse_args()
    try:
        wanted = requirements(args.require)
    except (OSError, ValueError) as exc:
        cli.error(str(exc))
    result = inventory(args.arch, args.archives, args.source_cache, args.apt_metadata, wanted)
    json.dump(result, sys.stdout, indent=2, sort_keys=True)
    print()
    return int(bool(result["errors"] or result["missing_direct_packages"]))


if __name__ == "__main__":
    sys.exit(main())
