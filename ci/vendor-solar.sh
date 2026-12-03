#!/usr/bin/env bash
# Vendors the Solar icons the notch uses (master plan §3.3): @iconify-json/solar 1.2.18 from npm, the tarball's
# SHA-512 checked against the registry's dist.integrity, each name in icons.list written as a 24x24 currentColor SVG.
set -Eeuo pipefail
cd "$(dirname "$0")/.."; ASSETS=os/nexiloop/island/assets; VER=1.2.18
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
curl -sSfL "https://registry.npmjs.org/@iconify-json/solar/$VER" -o "$T/meta.json"
curl -sSfL "https://registry.npmjs.org/@iconify-json/solar/-/solar-$VER.tgz" -o "$T/solar.tgz"
want=$(python3 -c "import json;print(json.load(open('$T/meta.json'))['dist']['integrity'])")
got="sha512-$(openssl dgst -sha512 -binary "$T/solar.tgz" | base64 -w0)"
[ "$want" = "$got" ] || { echo "integrity mismatch: $got != $want" >&2; exit 1; }
echo "integrity OK $got"
tar -C "$T" -xzf "$T/solar.tgz"
rm -rf "$ASSETS/icons/solar"; mkdir -p "$ASSETS/icons/solar"
python3 - "$T/package/icons.json" "$ASSETS/icons.list" "$ASSETS/icons/solar" <<'PY'
import json, sys, os
data = json.load(open(sys.argv[1])); icons = data["icons"]; aliases = data.get("aliases", {})
names = [n for line in open(sys.argv[2]) if not line.startswith("#") for n in line.split()]
missing = []
for n in names:
    src = n
    while src not in icons and src in aliases:
        src = aliases[src]["parent"]
    if src not in icons:
        missing.append(n); continue
    i = icons[src]; w = i.get("width", data.get("width", 24)); h = i.get("height", data.get("height", 24))
    open(os.path.join(sys.argv[3], n + ".svg"), "w").write(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" color="#ffffff">{i["body"]}</svg>\n')
if missing:
    sys.exit("missing icons: " + " ".join(missing))
print(len(names), "icons written")
PY
cat > "$ASSETS/icons/LICENSE-solar.txt" <<'L'
Solar Icons by 480 Design, https://github.com/480-Design/Solar-Icon-Set
Licensed under the Creative Commons Attribution 4.0 International licence (CC BY 4.0),
https://creativecommons.org/licenses/by/4.0/. Adapted: taken from @iconify-json/solar 1.2.18 and
written as single SVG files with currentColor; no other change.
L
total=$(du -cb "$ASSETS"/icons/solar/*.svg | tail -1 | cut -f1); echo "total SVG bytes: $total"
[ "$total" -le 409600 ] || { echo "over 400 KB" >&2; exit 1; }
