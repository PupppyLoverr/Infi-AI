#!/usr/bin/env python3
"""Record one idle snapshot inside the installed guest, not on the VM host."""
import argparse
import json
from pathlib import Path
from time import time

TARGET_BYTES = 100_000_000


def mem_fields(path: Path) -> dict[str, int]:
    fields = {}
    for line in path.read_text().splitlines():
        key, sep, value = line.partition(":")
        parts = value.split()
        if sep and len(parts) == 2 and parts[1] == "kB":
            fields[key] = int(parts[0]) * 1024
    return fields


def sample(proc: Path, pids: list[int]) -> dict:
    fields = mem_fields(proc / "meminfo")
    total, available = fields["MemTotal"], fields["MemAvailable"]
    swap_total, swap_free = fields["SwapTotal"], fields["SwapFree"]
    if not (0 <= available <= total and 0 <= swap_free <= swap_total):
        raise ValueError("Invalid guest memory accounting")
    per_process = {}
    for pid in sorted(set(pids)):
        if pid <= 0:
            raise ValueError("Process IDs must be positive")
        try:
            per_process[pid] = mem_fields(proc / str(pid) / "smaps_rollup")["Pss"]
        except (FileNotFoundError, PermissionError, ProcessLookupError, KeyError):
            per_process[pid] = None  # Missing or unreadable is not zero.
    return {
        "guest_total_bytes": total,
        "guest_available_bytes": available,
        "guest_used_bytes": total - available,
        "swap_used_bytes": swap_total - swap_free,
        "selected_process_pss_bytes": per_process,
        "whole_guest_idle_target_bytes": TARGET_BYTES,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--commit", required=True, help="Commit used to build the installed image")
    parser.add_argument("--label", required=True, help="Renderer, architecture, and sample time tag")
    parser.add_argument("--pid", type=int, action="append", default=[],
                        help="Record the selected guest process PSS separately (repeatable)")
    args = parser.parse_args()
    print(json.dumps({
        "timestamp_unix": time(),
        "commit": args.commit,
        "label": args.label,
        **sample(Path("/proc"), args.pid),
    }, sort_keys=True))


if __name__ == "__main__":
    main()
