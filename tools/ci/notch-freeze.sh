#!/usr/bin/env bash
# The notch is Grok's notch, byte for byte (docs/MASTERPLAN-CONSOLIDATION.md §2.1).
# Fails when any notch path differs from grok-master-rewrite @ f8e74b32, except in commits
# whose subject starts with "notch-freeze-exception:" (build-only changes, no behaviour).
set -Eeuo pipefail
BASE=f8e74b32208e6d05ee4cb60bfc990e3427cc8209
cd "$(git rev-parse --show-toplevel)"
PATHS=(
  os/cutefish/compositor/src/shell/island
  os/nexiloop/island
  os/cutefish/compositor/tests/island_data_test.cpp
  third-party/cupertino/crates/cupertino-defaults/src/notch.rs
  third-party/cupertino/crates/cupertino-settings/src/pane_notch.rs
  third-party/cupertino/crates/cupertino-settings/tests/notch.rs
  ci/vm/notch-scenarios.sh
  ci/vm/notch-gates-vm.sh
  ci/vm/notch-fixtures.sh
  docs/grok-handoff/NOTCH-LOCK-DESIGN-REPORT.md
  docs/grok-handoff/NOTCH-LOCK-MASTER-PLAN.md
  docs/grok-handoff/notch-lock.md
)
git cat-file -e "$BASE^{commit}" 2>/dev/null || git fetch -q origin "$BASE" 2>/dev/null || git fetch -q origin grok-master-rewrite
changed=$(git diff --name-only "$BASE" HEAD -- "${PATHS[@]}")
if [[ -z "$changed" ]]; then
  echo "notch-freeze: every notch path matches $BASE"
  exit 0
fi
# A change is allowed only when every commit that touched it is an approved exception.
bad=0
while read -r f; do
  while read -r sha subject; do
    [[ "$subject" == notch-freeze-exception:* ]] || { echo "notch-freeze: $f changed by $sha \"$subject\""; bad=1; }
  done < <(git log --format='%h %s' "$BASE"..HEAD -- "$f")
done <<< "$changed"
if (( bad )); then
  echo "notch-freeze: FAILED. The notch must stay byte-identical to grok-master-rewrite @ ${BASE:0:8}."
  exit 1
fi
echo "notch-freeze: changes present only in notch-freeze-exception commits:"; echo "$changed"
