#!/usr/bin/env bash
# Unit test for ci/compare-ref.py on two refs: a ref against itself passes; ref-03 against ref-04 does not.
set -e; R=/workspace/infi-ai-design/refs; T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 "$(dirname "$0")/compare-ref.py" --ref $R/ref-03.png --shot $R/ref-03.png --out $T/a.png --title self >/dev/null
python3 -c "import json,sys; m=json.load(open('$T/a.json')); assert m['pass'] and m['ssim']>0.99, m"
python3 "$(dirname "$0")/compare-ref.py" --ref $R/ref-03.png --shot $R/ref-04.png --out $T/b.png --title other >/dev/null
python3 -c "import json; m=json.load(open('$T/b.json')); assert not m['pass'], m"
test -s $T/a.png && test -s $T/b.png && echo "compare-ref: 2/2 PASS"
