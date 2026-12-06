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
        live_only = int(d.get("cutefish-instal", 0)) + int(d.get("nexiloop-setup-", 0))
        user -= live_only
        ok = "PASS" if user <= BUDGET[stage] else "MISS"
        print(f"**{stage}**: session {user} MB PSS (live user's processes, less the live-only installer's {live_only} MB) (budget {BUDGET[stage]} MB: {ok}); "
              f"all userspace {d.get('TOTAL', '?')} MB; `free` used {d.get('USED_FREE_M', '?')} MB\n")
        print("| MB | process |\n|---:|---|")
        for v, n in rows:
            if n not in ("USER", "TOTAL", "USED_FREE_M"):
                print(f"| {v} | {n} |")
        print()
    if st.get("desktop"):
        print(f"Desktop reached {st['desktop'][0][0]} s after the kernel started.\n")
    for v, n in st.get("disk", []):
        print(f"Root file system: {v} MB\n")
    for v, n in st.get("root", []):
        gb = int(v) / 1e9
        print(f"Root file system used: {int(v):,} B = {gb:.3f} GB (decimal; budget 2.000 GB: {'PASS' if gb <= 2.0 else 'MISS'})\n")
    sizes = st.get("pkgsize", [])
    if sizes:
        print("<details><summary>40 largest installed packages</summary>\n\n| MB | package |\n|---:|---|")
        for v, n in sizes:
            print(f"| {int(v) // 1024} | {n} |")
        print("</details>\n")
    diag = [n for _, n in st.get("diag", [])]
    if diag:
        print("<details><summary>Session diagnostics</summary>\n\n```\n" + "\n".join(diag) + "\n```\n</details>\n")
    nl = {n: v for v, n in st.get("nl", [])}
    if "package-missing" in nl:
        print("**nL Intelligence**: not in this image (the packages it was built from predate it)\n")
    elif nl:
        num = lambda k: int(nl[k]) if nl.get(k, "").isdigit() else None
        idle, off, after = num("idle-pss-mb"), num("processes-while-off"), num("processes-after-disable")
        verdict = lambda ok: "PASS" if ok else "MISS"
        print("**nL Intelligence**: "
              f"off: {off} processes ({verdict(off == 0)}); "
              f"on and idle: {idle} MB PSS (budget 30 MB: {verdict(idle is not None and idle <= 30)}); "
              f"after use: {nl.get('after-use-pss-mb', '?')} MB; "
              f"turned off again: {after} processes ({verdict(after == 0)}); "
              f"package {int(nl.get('package-installed-kb', '0') or 0) // 1024} MB installed\n")
        for v, n in st.get("nltext", []):
            print(f"- {v}: `{n[:200]}`")
        print()
    hb = st.get("hifi-budget", [])
    if hb:
        limits = {"one-active": 100, "all-live": 250}
        want = {"one-active": 1, "all-live": 5}
        print("**Hi-Fi memory** (five light pages from five local sites; the whole browser's PSS, as Hi-Fi reports it):\n")
        for v, n in hb:
            words = n.split()
            label = words[0] if words else "?"
            if label not in limits:
                mb = int(v) / 1024 if v.isdigit() else 0
                print(f"- {label}: {mb:.0f} MB ({' '.join(words[1:])}; for comparison, not a gate)")
                continue
            mb = int(v) / 1024 if v.isdigit() else 0
            live = next((int(w[5:]) for w in words if w.startswith("live=") and w[5:].isdigit()), -1)
            ok = v.isdigit() and int(v) > 0 and mb <= limits[label] and live == want[label]
            print(f"- {label}: {mb:.0f} MB ({' '.join(words[1:])}; budget {limits[label]} MB with {want[label]} live: {'PASS' if ok else 'MISS'})")
        print()
        procs, maps = st.get("hifi-proc", []), st.get("hifi-map", [])
        labels = list(limits) + [w[0] for _, n in hb for w in [n.split()] if w and w[0] not in limits]
        for label in labels:
            by = {}
            for v, n in procs:
                w = n.split()
                if len(w) >= 2 and w[0] == label and v.isdigit():
                    c = by.setdefault(w[1], [0, 0])
                    c[0] += int(v); c[1] += 1
            if not by:
                continue
            print(f"<details><summary>Hi-Fi {label}: where the memory is</summary>\n\n| MB | process | count |\n|---:|---|---:|")
            for name, (kb, count) in sorted(by.items(), key=lambda x: -x[1][0]):
                print(f"| {kb / 1024:.1f} | {name} | {count} |")
            rows = [(int(v), n.split(None, 2)) for v, n in maps if v.isdigit()]
            rows = [(kb, w[1], w[2]) for kb, w in rows if len(w) == 3 and w[0] == label]
            if rows:
                print("\n| MB | process | mapping |\n|---:|---|---|")
                for kb, proc, mapping in sorted(rows, key=lambda r: -r[0])[:30]:
                    print(f"| {kb / 1024:.1f} | {proc} | `{mapping}` |")
            print("</details>\n")
    music, checks = st.get("music", []), st.get("musiccheck", [])
    if music or checks:
        ok = sum(v == "1" for v, _ in checks)
        print(f"**Notch media viewer** ({ok} of {len(checks)} checks pass, each read back from the player over MPRIS):\n")
        for _, n in music:
            print(f"- {n[:240]}")
        for v, n in checks:
            print(f"- {'PASS' if v == '1' else 'MISS'}: {n[:240]}")
        print()
    miss = [n for _, n in st.get("apps-missing", [])]
    if miss:
        print("Apps not found: " + ", ".join(miss) + "\n")
