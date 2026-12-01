#!/bin/bash
# Static zero-stub, security, LF line-ending, and bloat guard for Solyra OS.
set -euo pipefail

repo=$(cd "$(dirname "$0")/../.." && pwd)
cd "$repo"
fail=0
err() { echo "FAIL: $*" >&2; fail=1; }

PYBIN=$(command -v python3 >/dev/null 2>&1 && echo python3 || echo python)

# 1. No disabled PKGBUILD check() { return 0; }
for pb in pkg/*/PKGBUILD; do
  if "$PYBIN" - "$pb" <<'PY'
import re, sys
s = open(sys.argv[1], 'r', encoding='utf-8').read()
m = re.search(r'check\s*\(\s*\)\s*\{([^}]*)\}', s, re.S)
if m and re.fullmatch(r'\s*return\s+0\s*;?\s*', m.group(1)):
    sys.exit(0)
sys.exit(1)
PY
  then
    err "$pb has a stubbed check() { return 0; }"
  fi
done

# 2. No legacy Hyprland 0.54 string dispatchers in QML or solyra-control
if grep -rnE 'Hyprland\.dispatch\("[^"]*focuswindow|Hyprland\.dispatch\("exit"|hyprctl[^"]*dispatch\s+focuswindow' shell/qs/ iso/airootfs/usr/local/bin/solyra-control 2>/dev/null; then
  err "legacy non-Lua Hyprland dispatcher found (must use hl.dsp.*)"
fi

# 3. StorageCleanerWidget must never pass a dropped user path directly to rm -rf,
#    and must require confirmation + Trash
# shellcheck disable=SC2016
if grep -rnE 'rm -rf[^"\n]*"\$1"|rm -rf[^"\n]*\$1' shell/qs/StorageCleanerWidget.qml 2>/dev/null; then
  err "unconfirmed rm -rf of dropped path found in StorageCleanerWidget.qml"
fi
if ! grep -q 'confirmPendingTrash' shell/qs/StorageCleanerWidget.qml || ! grep -q 'gio trash' shell/qs/StorageCleanerWidget.qml; then
  err "StorageCleanerWidget.qml missing confirmation/Trash safeguard"
fi

# 4. UsageWidget must not ship hardcoded fake defaults (59% / 6%)
if grep -rnE 'claudeLeft:\s*59|codexLeft:\s*6' shell/qs/UsageWidget.qml 2>/dev/null; then
  err "hardcoded fake AI usage defaults found in UsageWidget.qml"
fi

# 5. Single ClipHistory instance (must not be instantiated inside Island.qml)
if grep -rn 'ClipHistory\s*{' shell/qs/Island.qml 2>/dev/null; then
  err "duplicate ClipHistory found in Island.qml"
fi

# 6. No sh -lc in Terminal Agent CLI runner
if grep -rn 'arg("-lc")' apps/terminal/src/ 2>/dev/null; then
  err "sh -lc shell wrapper found in apps/terminal/src/"
fi

# 7. Zero CRLF in shell scripts, QML, Lua, Python, PKGBUILDs, and edited Rust
"$PYBIN" - <<'PY' || fail=1
from pathlib import Path
import sys
patterns = [
    'shell/qs/*.qml', 'shell/hypr/*.lua', 'iso/packages.solyra',
    'iso/airootfs/usr/share/solyra/packages.solyra', 'iso/build.sh',
    'iso/airootfs/usr/local/bin/*', 'pkg/*/PKGBUILD', 'pkg/solyra-files/solyra-files',
    'tools/ci/*.sh', 'tools/vm/*.sh', 'tools/vm/*.py', 'tools/install-solyra.sh',
    'tests/*.py', 'apps/terminal/src/agent_cli.rs',
    '.github/workflows/vm.yml', '.github/workflows/iso.yml'
]
bad = []
for pat in patterns:
    for p in Path('.').glob(pat):
        if p.is_file() and b'\r' in p.read_bytes():
            bad.append(str(p))
if bad:
    print('FAIL: CRLF line endings detected in:', bad, file=sys.stderr)
    sys.exit(1)
print('OK: LF line endings clean')
PY

# 8. Reject refs-research bloat and >15 MB reference files
if [ -d refs-research ]; then
  err "refs-research/ bloat directory must not exist"
fi
large_refs=$(find references -type f -size +15M 2>/dev/null || true)
if [ -n "$large_refs" ]; then
  err "oversized (>15 MB) file in references/: $large_refs"
fi

# 9. No /tmp default socket in solyra-control
if grep -rnE '"/tmp/solyra-control\.sock"' iso/airootfs/usr/local/bin/solyra-control 2>/dev/null; then
  err "world-writable /tmp default socket found in solyra-control"
fi

if [ "$fail" -ne 0 ]; then
  exit 1
fi
echo "OK: tools/ci/no-stubs.sh passed all static checks"
