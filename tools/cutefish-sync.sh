#!/usr/bin/env bash
# Refresh one vendored Cutefish repository under os/cutefish/<local-dir> to
# upstream's newest commit and update its pin in os/cutefish/UPSTREAM.md.
# Usage:
#   tools/cutefish-sync.sh <local-dir> [upstream-repo-name]
# Examples:
#   tools/cutefish-sync.sh packaging
#   tools/cutefish-sync.sh compositor cutefish-compositor
set -euo pipefail

local_dir="${1:?usage: cutefish-sync.sh <local-dir> [upstream-repo]}"
upstream_repo="${2:-$local_dir}"

case "$local_dir" in
  toolkit) upstream_repo="${2:-cutefish-toolkit}" ;;
  compositor) upstream_repo="${2:-cutefish-compositor}" ;;
  core) upstream_repo="${2:-cutefish-core}" ;;
  dm) upstream_repo="${2:-cutefish-dm}" ;;
  framework) upstream_repo="${2:-cutefish-framework}" ;;
  installer) upstream_repo="${2:-cutefish-installer}" ;;
  computer-use) upstream_repo="${2:-cutefish-computer-use}" ;;
esac

root="$(git rev-parse --show-toplevel)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

git clone -q --depth 1 "https://github.com/cutefishos/${upstream_repo}.git" "$tmp/src"
pin="$(git -C "$tmp/src" log -1 --format='%H|%cI')"
sha="${pin%|*}"
date="${pin#*|}"

dest="$root/os/cutefish/$local_dir"
rm -rf "$dest"
mkdir -p "$dest"
git -C "$tmp/src" archive HEAD | tar -x -C "$dest"

python3 - "$root/os/cutefish/UPSTREAM.md" "$local_dir" "$upstream_repo" "$sha" "$date" <<'PY'
import re, sys
path, local_dir, up_repo, sha, date = sys.argv[1:]
text = open(path, encoding="utf-8").read()
pat = re.compile(rf"^\| {re.escape(local_dir)} \|.*$", re.M)
row = f"| {local_dir} | https://github.com/cutefishos/{up_repo} | {sha} | {date} | see repository licence files |"
text = pat.sub(row, text) if pat.search(text) else text.rstrip("\n") + "\n" + row + "\n"
with open(path, "w", encoding="utf-8", newline="\n") as fh:
    fh.write(text)
PY

echo "Synced os/cutefish/$local_dir <- cutefishos/$upstream_repo @ $sha ($date)"
