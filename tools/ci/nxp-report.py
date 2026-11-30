#!/usr/bin/env python3
"""Parse Step 0 / CI nexiloop-probe output files against §9 budgets."""

from __future__ import annotations

import re
import sys
from pathlib import Path


def parse_nxp(path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    if not path.exists():
        return data
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line.startswith("NXP "):
            continue
        body = line[4:].strip()
        for key, val in re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", body):
            data[key] = val
    return data


def fmt_budget(val_str: str | None, limit: int, unit: str = "MB") -> str:
    if not val_str or not val_str.isdigit():
        return "n/a"
    v = int(val_str)
    tag = "PASS" if v <= limit else f"OVER (+{v - limit} {unit})"
    return f"{v} {unit} (budget ≤ {limit} {unit}: **{tag}**)"


def main(argv: list[str]) -> int:
    print("## nexiloopOS Debian 13 + Cutefish — Step 0 / CI Measurements\n")
    print("| Profile | Compositor+Stack Idle PSS | 10-App Session PSS | SquashFS / Root | Boot Wait | OpenCode |")
    print("|---|---|---|---|---|---|")
    for raw in argv:
        p = Path(raw)
        label = p.stem.replace("nxp-", "")
        d = parse_nxp(p)
        if not d:
            print(f"| `{label}` | *(no probe lines captured)* | — | — | — | — |")
            continue
        idle = fmt_budget(d.get("cutefish_stack_pss_mb"), 200)
        ten = fmt_budget(d.get("session_pss_mb"), 1024)
        disk = f"{d.get('squashfs_mb', '?')} MB squashfs / {d.get('root_used_mb', '?')} MB root"
        boot = f"{d.get('boot_wait_s', '?')} s"
        oc = d.get("opencode", "n/a")
        print(f"| `{label}` | {idle} | {ten} | {disk} | {boot} | `{oc}` |")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
