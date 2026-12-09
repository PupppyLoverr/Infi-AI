#!/usr/bin/env bash
# Fails if any frozen notch path differs from the baseline (the consolidated notch at 37dc4f9e2, 9 Dec 2026; was grok-master-rewrite at 5edf713b).
# A build-only exception must be its own commit titled "notch-freeze-exception:"; those commits'
# changes are subtracted before the check.
set -Eeuo pipefail
cd "$(dirname "$0")/../.."
BASE="${NOTCH_BASE:-37dc4f9e2a425074e57dc3f1e0af98668213ea8e}"
mapfile -t paths < ci/freeze/notch-paths.txt
exc=$(git log --format=%H --grep='^notch-freeze-exception:' "$BASE"..HEAD || true)
if [ -n "$exc" ]; then echo "exception commits: $exc"; fi
changed=$(git diff --name-only "$BASE" HEAD -- "${paths[@]}")
bad=0
for f in $changed; do
  ok=0
  for c in $exc; do git show --name-only --format= "$c" | grep -qx "$f" && ok=1; done
  if [ $ok = 0 ]; then echo "FROZEN PATH CHANGED: $f"; bad=1; fi
done
[ $bad = 0 ] && echo "notch-freeze: OK (${#paths[@]} paths, baseline ${BASE:0:8})"
exit $bad
