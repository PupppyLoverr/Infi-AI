#!/usr/bin/env bash
# Solyra OS Zero-Stub & Line-Ending CI Gate
set -euo pipefail

ROOT="${1:-$(git rev-parse --show-toplevel 2>/dev/null || pwd)}"
cd "$ROOT"

fail=0

echo "[gate] Checking for forbidden stubs/mocks/placeholders in shipped paths..."
SHIPPED_PATHS=(
  "shell/qs"
  "apps/terminal/src"
  "apps/terminal/ui"
  "iso/airootfs/usr/local/bin"
  "pkg"
)

if rg -n --glob '!*.md' \
  -e '\btodo!\s*\(' \
  -e '\bunimplemented!\s*\(' \
  -e 'panic!\s*\(\s*"not implemented' \
  -e '//\s*(TODO|FIXME)\b' \
  -e '\bXXX\b' \
  -e 'coming soon' \
  -e 'check\(\)\s*\{\s*return 0' \
  "${SHIPPED_PATHS[@]}"; then
  echo "FAIL: Forbidden stub/TODO/disabled-check marker found in shipped paths."
  fail=1
fi

echo "[gate] Checking for forbidden legacy Hyprland 0.57 string dispatchers..."
if rg -n \
  -e 'hyprctl.*dispatch.*(focuswindow|exit)\b' \
  shell/qs iso/airootfs/usr/local/bin; then
  echo "FAIL: Legacy Hyprland dispatcher found (use hl.dsp.* Lua dispatchers)."
  fail=1
fi

echo "[gate] Checking for unsafe shell interpolation in ScreenshotTool.qml..."
if rg -n '" *\+ *out *\+ *"' shell/qs/ScreenshotTool.qml; then
  echo "FAIL: Unsafe shell interpolation of output path in ScreenshotTool.qml."
  fail=1
fi

echo "[gate] Checking for unconfirmed rm -rf on dropped paths in StorageCleanerWidget.qml..."
if rg -n 'rm -rf.*\$1' shell/qs/StorageCleanerWidget.qml; then
  echo "FAIL: Unconfirmed rm -rf on dropped path found in StorageCleanerWidget.qml."
  fail=1
fi

echo "[gate] Checking for CRLF line endings in tracked text & script files..."
crlf_files=$(python3 - <<'PY'
import os, subprocess, sys
exts = (".qml", ".lua", ".luau", ".rs", ".sh", ".py", ".toml", ".json", ".md", ".yml", ".yaml", ".conf")
try:
    out = subprocess.check_output(["git", "ls-files"], stderr=subprocess.DEVNULL).decode("utf-8").splitlines()
except Exception:
    out = []
    for root, dirs, files in os.walk("."):
        dirs[:] = [d for d in dirs if d not in (".git", "target", "refs-research", "third-party")]
        for f in files:
            out.append(os.path.relpath(os.path.join(root, f), "."))
bad = []
for p in out:
    if p.startswith("docs/shots/") or p.startswith("references/"):
        continue
    if p.endswith(exts) or p.endswith("/PKGBUILD") or p == "PKGBUILD" or p.startswith("iso/airootfs/usr/local/bin/"):
        try:
            with open(p, "rb") as fh:
                if b"\r" in fh.read():
                    bad.append(p)
        except OSError:
            pass
for b in bad:
    print(b)
PY
)
if [ -n "$crlf_files" ]; then
  echo "FAIL: CRLF line endings found in:"
  echo "$crlf_files"
  fail=1
fi

echo "[gate] Verifying solyra-control shebang..."
first_line=$(head -n 1 iso/airootfs/usr/local/bin/solyra-control)
if [ "$first_line" != "#!/usr/bin/env python3" ]; then
  echo "FAIL: solyra-control shebang is '$first_line' (expected '#!/usr/bin/env python3')."
  fail=1
fi

if [ "$fail" -ne 0 ]; then
  exit 1
fi
echo "[gate] All no-stubs, dispatcher, safety, and LF checks PASSED."
