#!/usr/bin/env bash
# Refresh one vendored Cutefish repository to upstream's newest commit:
#   tools/cutefish-sync.sh packaging
# Replaces os/cutefish/<repo> with upstream's tree and updates its pin in
# os/cutefish/UPSTREAM.md. Review the diff; our own changes to vendored files
# must be re-applied if upstream touched the same lines (git shows them).
set -euo pipefail
repo="$1"
root="$(git rev-parse --show-toplevel)"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
git clone -q --depth 1 "https://github.com/cutefishos/$repo" "$tmp/src"
pin="$(git -C "$tmp/src" log -1 --format='%H|%cI')"
dest="$root/os/cutefish/$repo"
rm -rf "$dest"; mkdir -p "$dest"
git -C "$tmp/src" archive HEAD | tar -x -C "$dest"
python3 - "$root/os/cutefish/UPSTREAM.md" "$repo" "${pin%|*}" "${pin#*|}" <<'PY'
import re, sys
p, repo, sha, date = sys.argv[1:]
s = open(p).read()
row = re.compile(r"^\| %s \|.*$" % re.escape(repo), re.M)
new = "| %s | https://github.com/cutefishos/%s | %s | %s | see the repository's licence files |" % (repo, repo, sha, date)
s = row.sub(new, s) if row.search(s) else s.rstrip("\n") + "\n" + new + "\n"
open(p, "w").write(s)
PY
echo "$repo -> ${pin%|*}"
