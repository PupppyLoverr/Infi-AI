#!/usr/bin/env bash
# Re-vendors Cupertino Settings into third-party/cupertino from a checkout of orafaelfragoso/cupertino:
#   ci/vendor-cupertino.sh /path/to/cupertino
set -Eeuo pipefail
SRC="${1:?cupertino checkout}"; V="$(cd "$(dirname "$0")/.." && pwd)/third-party/cupertino"
closure=$(cd "$SRC" && cargo metadata --format-version 1 | python3 -c '
import json,sys
m=json.load(sys.stdin); pk={p["id"]:p for p in m["packages"]}; ws=set(m["workspace_members"])
res={n["id"]:n for n in m["resolve"]["nodes"]}
st=[i for i in ws if pk[i]["name"]=="cupertino-settings"]; seen=set()
while st:
  i=st.pop()
  if i in seen: continue
  seen.add(i); st+=[d["pkg"] for d in res[i]["deps"] if d["pkg"] in ws]
print(" ".join(sorted(pk[i]["name"] for i in seen)))')
rm -rf "$V/crates" "$V/data"; mkdir -p "$V/crates" "$V/data"
for c in $closure; do cp -a "$SRC/crates/$c" "$V/crates/"; done
cp -a "$SRC"/data/{theme,assets,icons,build-commit} "$V/data/"
cp "$SRC"/{Cargo.lock,rust-toolchain.toml,LICENSE} "$V/"
python3 - "$SRC/Cargo.toml" "$V/Cargo.toml" <<'PY'
import re,sys
s=open(sys.argv[1]).read().replace('members = ["crates/*", "xtask"]','members = ["crates/*"]')
s=re.sub(r'exclude = \[[^\]]*\]\n','',s)
if '[patch.crates-io]' in s: s=s[:s.index('[patch.crates-io]')].rstrip()+'\n'
open(sys.argv[2],'w').write(s)
PY
echo "vendored: $closure"
