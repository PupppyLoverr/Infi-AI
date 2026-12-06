#!/usr/bin/env bash
# Hi-Fi's memory budgets, measured on this machine (H2).
#
#   tools/ci/hifi-budget.sh [HI-FI] [SECONDS]
#
# Serves five light pages from five local sites (127.0.0.1 to 127.0.0.5, so each is its own site and
# web process) and runs Hi-Fi's measured mode twice:
#   one-active  the first tab shown, the other four asleep      budget 100 MB PSS
#   all-live    all five tabs awake                              budget 250 MB PSS
# The figure is the whole browser: the UI process, the network process and every web process.
# Hi-Fi reports it itself (--budget --report) and quits; nothing is saved and no services start.
#
# Needs a machine where WebKit's sandbox (bubblewrap) can create user namespaces: a desktop, a VM, or
# a CI runner. Inside a container with the default seccomp profile the web processes cannot start;
# the script says so rather than report a number for pages that never loaded. With no compositor
# (WAYLAND_DISPLAY unset) Hi-Fi runs headless. The VM probe (nexiloop-probe) runs the same
# measurement on the booted image, and the debian workflow gates on it.
set -euo pipefail

hifi="${1:-hi-fi}"
wait="${2:-25}"
port="${HIFI_BUDGET_PORT:-8790}"
command -v "$hifi" >/dev/null || { echo "hifi-budget: $hifi not found" >&2; exit 2; }
"$hifi" --help 2>&1 | grep -q -- '--budget' || { echo "hifi-budget: $hifi has no --budget" >&2; exit 2; }

if ! unshare --user --map-root-user true 2>/dev/null; then
    echo "hifi-budget: user namespaces are not available here, so WebKit's sandboxed web processes" >&2
    echo "cannot start; run this on a desktop, a VM or a CI runner (the VM probe measures the image)." >&2
    exit 3
fi

dir="$(mktemp -d)"
trap 'kill "${srv:-0}" 2>/dev/null || true; rm -rf "$dir"' EXIT
for i in 1 2 3 4 5; do
    {
        printf '<!doctype html><meta charset=utf-8><title>Light page %s</title>' "$i"
        printf '<style>body{font:16px/1.5 sans-serif;margin:40px auto;max-width:640px;color:#222}h1{color:#2a6}</style>'
        printf '<h1>Light page %s</h1>' "$i"
        for p in 1 2 3 4 5 6 7 8; do
            printf '<p>Paragraph %s: a plain page of text and one style sheet, so the run measures the browser and not a heavy site.</p>' "$p"
        done
    } > "$dir/p$i.html"
done
python3 -m http.server "$port" --bind 0.0.0.0 --directory "$dir" >/dev/null 2>&1 &
srv=$!
for _ in $(seq 20); do
    python3 -c 'import sys, urllib.request; urllib.request.urlopen(sys.argv[1], timeout=1)' \
        "http://127.0.0.1:$port/p1.html" 2>/dev/null && break
    sleep 0.25
done
urls=()
for i in 1 2 3 4 5; do urls+=("http://127.0.0.$i:$port/p$i.html"); done

fail=0
run() { # run LABEL LIVE MB [--live]
    local label="$1" live="$2" mb="$3" out
    shift 3
    out="$(HIFI_NEW_INSTANCE=1 timeout $((wait + 60)) "$hifi" --budget "$@" --report "$wait" "${urls[@]}" 2>/dev/null || true)"
    python3 - "$label" "$live" "$mb" "$out" <<'PY' || fail=1
import json, sys
label, live, mb, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
try:
    j = json.loads(out[out.index("{"):out.rindex("}") + 1])
except ValueError:
    print(f"{label}: no report from Hi-Fi")
    sys.exit(1)
used = j["pss_kb"] / 1024
ok = 0 < used <= mb and j["live_tabs"] == live
print(f"{label}: {used:.0f} MB PSS, {j['live_tabs']} live of {j['tabs']} tabs, {j['processes']} processes "
      f"(budget {mb} MB with {live} live: {'PASS' if ok else 'MISS'})")
sys.exit(0 if ok else 1)
PY
}
run one-active 1 100
run all-live 5 250 --live
exit "$fail"
