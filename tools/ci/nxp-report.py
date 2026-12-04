#!/usr/bin/env python3
"""Summarise nexiloop-probe output (NXP lines) against the plan's budgets.
Usage: nxp-report.py nxp-<label>.txt ..."""
import os, sys

BUDGET = {"idle": 200, "apps": 1024}

def parse(path):
    st = {}
    for line in open(path, errors="replace"):
        p = line.split()
        if len(p) >= 4 and p[0] == "NXP":
            st.setdefault(p[1], []).append((p[2], " ".join(p[3:])))
        elif len(p) >= 2 and p[0] == "NXP":
            st.setdefault(p[1], [])
    return st

print("## nexiloopOS on Debian 13 + Cutefish: measurements\n")
for path in sys.argv[1:]:
    label = os.path.basename(path)[4:-4]
    if not os.path.exists(path) or not os.path.getsize(path):
        print(f"### {label}\n\nNo probe output (the boot did not reach the desktop).\n")
        continue
    st = parse(path)
    print(f"### {label}\n")
    if "error" in st:
        print("Probe error: " + ", ".join(n for _, n in st["error"]) + "\n")
    for stage in ("idle", "apps"):
        rows = st.get(stage, [])
        if not rows:
            continue
        d = {n: v for v, n in rows}
        user = int(d.get("USER", 0))
        # The live ISO starts the installer for its user; an installed system
        # has none, so the budget is judged without it.
        live_only = int(d.get("cutefish-instal", 0))
        user -= live_only
        ok = "PASS" if user <= BUDGET[stage] else "MISS"
        print(f"**{stage}**: session {user} MB PSS (live user's processes, less the live-only installer's {live_only} MB) (budget {BUDGET[stage]} MB: {ok}); "
              f"all userspace {d.get('TOTAL', '?')} MB; `free` used {d.get('USED_FREE_M', '?')} MB\n")
        print("| MB | process |\n|---:|---|")
        for v, n in rows:
            if n not in ("USER", "TOTAL", "USED_FREE_M"):
                print(f"| {v} | {n} |")
        print()
    for v, n in st.get("disk", []):
        print(f"Root file system: {v} MB\n")
    size = {n: v for v, n in st.get("size", [])}
    if size:
        inst = int(size.get("INSTALLED_MB", 0))
        print(f"**Installed size** (sum of Installed-Size): {inst} MiB = {inst * 1048576 / 1e9:.2f} GB decimal "
              f"(budget 2.0 GB: {'PASS' if inst * 1048576 <= 2e9 else 'MISS'}); live root used {size.get('ROOT_USED_MB', '?')} MB\n")
        big = [(v, n[4:]) for v, n in st.get("size", []) if n.startswith("pkg:")]
        if big:
            print("<details><summary>40 largest packages (MiB)</summary>\n\n" + "\n".join(f"- {v} {n}" for v, n in big) + "\n</details>\n")
    for key in ("boot", "seat", "divert", "render"):
        rows = [n for _, n in st.get(key, [])]
        zr = [v for v, n in st.get(key, []) if n == "ZRAM_WAIT"]
        if rows:
            print(f"**{key}**: " + "; ".join(r for r in rows if r != "ZRAM_WAIT") + (f" (zram wait: {'yes' if zr and zr[0] == '1' else 'no'})" if zr else "") + "\n")
    diag = [n for _, n in st.get("diag", [])]
    if diag:
        print("<details><summary>Session diagnostics</summary>\n\n```\n" + "\n".join(diag) + "\n```\n</details>\n")
    miss = [n for _, n in st.get("apps-missing", [])]
    if miss:
        print("Apps not found: " + ", ".join(miss) + "\n")
