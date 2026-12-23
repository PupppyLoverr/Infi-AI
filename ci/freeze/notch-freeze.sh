#!/usr/bin/env bash
# Fails if any frozen notch path differs from the baseline (the consolidated notch at a498c4a4d, 16 Dec 2026).
# A build-only exception must be its own commit titled "notch-freeze-exception:"; those commits'
# changes are subtracted before the check.
set -Eeuo pipefail
cd "$(dirname "$0")/../.."
BASE="${NOTCH_BASE:-a498c4a4de8174261242f06b8ab3927ae144380a}"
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
