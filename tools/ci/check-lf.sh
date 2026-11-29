#!/usr/bin/env bash
set -euo pipefail
# Enforce strict LF line endings across all tracked text/source files.

bad=0
if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  FILES_CMD="git ls-files"
else
  FILES_CMD="find shell apps pkg iso tools docs -type f"
fi
while IFS= read -r f; do
  [ -f "$f" ] || continue
  case "$f" in
    *.png|*.jpg|*.jpeg|*.webp|*.gif|*.ico|*.ttf|*.otf|*.woff|*.woff2|*.mp3|*.ogg|*.wav|*.pdf|*.zip|*.tar|*.gz|*.zst|*.bin|*.icns|*.rgba|*.vmx) continue ;;
    refs-research/*|third-party/cupertino/*|base/vmware/*) continue ;;
  esac
  if LC_ALL=C grep -q $'\r' "$f" 2>/dev/null; then
    echo "CRLF_FOUND: $f"
    bad=1
  fi
done < <($FILES_CMD)

if [ "$bad" -ne 0 ]; then
  echo "check-lf: FAILED — convert CRLF files to LF."
  exit 1
fi
echo "check-lf: PASS (all tracked Solyra text files use LF)"
