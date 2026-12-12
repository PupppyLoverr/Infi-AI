#!/usr/bin/env bash
# Denied-case & isolation policy checks for nexiloop-agent-desktop (single control service).
# Verifies:
# 1. Opt-in only: no autostart entry launches the agent desktop by default.
# 2. Bubblewrap sandbox flags isolate user home/host session and refuse host Wayland/X11 crossover.
# 3. Safe terminal launcher (nexiloop-open-terminal) has no shell eval.
set -euo pipefail
REPO="$(cd "$(dirname "$0")/../../.." && pwd)"
SCRIPT="$REPO/os/nexiloop/agent-desktop/nexiloop-agent-desktop"
TERM_BIN="$REPO/os/nexiloop/branding/bin/nexiloop-open-terminal"

test -x "$SCRIPT"
# Verify bubblewrap sandboxing is present and isolates session runtime
grep -q "bwrap" "$SCRIPT"
grep -q "weston" "$SCRIPT"
SANDBOX="$REPO/os/nexiloop/agent-desktop/agent-sandbox"
for flag in --unshare-user --unshare-pid --unshare-ipc --clearenv --seccomp --disable-userns; do
  grep -q -- "$flag" "$SANDBOX"
done
# Verify no autostart desktop file enables Agent Desktop unconditionally
if find "$REPO/os/nexiloop" -path '*/autostart/*agent-desktop*' 2>/dev/null | grep -q .; then
  echo "FAIL: agent-desktop must be opt-in only (found autostart entry)" >&2
  exit 1
fi
# Verify nexiloop-open-terminal contains no shell eval
if grep -qE '(^|[[:space:]])eval[[:space:]]' "$TERM_BIN"; then
  echo "FAIL: nexiloop-open-terminal must not use shell eval" >&2
  exit 1
fi
# Verify nexiloop-open-terminal safely parses quoted Exec= without executing shell metacharacters
TMPDIR_TEST="$(mktemp -d)"
trap 'rm -rf "$TMPDIR_TEST"' EXIT
mkdir -p "$TMPDIR_TEST/cfg/nexiloop" "$TMPDIR_TEST/data/applications"
cat > "$TMPDIR_TEST/cfg/nexiloop/default-apps.conf" <<'CONF'
terminal=test-term.desktop
CONF
cat > "$TMPDIR_TEST/data/applications/test-term.desktop" <<'DESK'
[Desktop Entry]
Type=Application
Name=TestTerm
Exec=/bin/echo "safe-arg" %F %%literal
DESK
OUT=$(XDG_CONFIG_HOME="$TMPDIR_TEST/cfg" XDG_DATA_HOME="$TMPDIR_TEST/data" "$TERM_BIN" '$(touch /tmp/pwned)' ';id')
EXPECTED='safe-arg %literal $(touch /tmp/pwned) ;id'
if [ "$OUT" != "$EXPECTED" ]; then
  echo "FAIL: unexpected exec output: got [$OUT], want [$EXPECTED]" >&2
  exit 1
fi
echo "PASS: agent-desktop isolation and safe Exec= parser checks"
