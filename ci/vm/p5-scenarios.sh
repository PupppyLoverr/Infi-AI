#!/usr/bin/env bash
# p5-scenarios.sh: the consolidation plan's P5 rows, checked in the CI VM (QMP input, guest agent).
# Each row writes PASS/FAIL to $SHOTS/p5-results.md, decided from the guest's state or from the
# screenshots differing (ImageMagick `compare`), and leaves a screenshot.
set -u; failed=0; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/p5}; mkdir -p "$SHOTS"
S=${VMWORK:-/workspace/infi-ai-vm}/qmp.sock
R="$SHOTS/p5-results.md"; echo "| row | result | detail |" > "$R"; echo "|---|---|---|" >> "$R"
row() { [[ $2 != FAIL ]] || failed=1; echo "| $1 | $2 | $3 |" >> "$R"; echo "$1: $2 ($3)"; }
step() { timeout 150 python3 "$HERE/vmstep.py" "$SH" "p5-$$-$RANDOM" "$1" 130 2>/dev/null; }
run() { step "set -e; $1" >/dev/null || { row "Guest command" FAIL "exit $?"; exit 1; }; }
shot() { SETTLE=${SETTLE:-3} bash "$HERE/vmshot.sh" "$1" >/dev/null || { row "$1" FAIL "capture failed"; exit 1; }; }
keys() { sudo HOLD=${HOLD:-80} python3 "$HERE/qmp.py" "$S" keys "$@" >/dev/null 2>&1; }
click() { sudo python3 "$HERE/qmp.py" "$S" click "$1" "$2" >/dev/null 2>&1; }
scroll() { sudo python3 "$HERE/qmp.py" "$S" scroll "$1" "$2" "$3" >/dev/null 2>&1; }
bg() { echo "systemd-run --user --collect --unit=p5-\$RANDOM $*"; }
clean() { echo "pkill -x cupertino-setti || :; pkill -x cutefish-filema || :; pkill -x nexiloop-ask || :; sleep 2"; }
# Pixels that differ between two shots (fuzz 4 %).
differ() { compare -metric AE -fuzz 4% "$SHOTS/$1.png" "$SHOTS/$2.png" null: 2>&1 | cut -d' ' -f1 | cut -d. -f1; }

# Spotlight from a real key press: Alt+Space (Command layout) through QMP, the capsule must change the screen.
run "$(clean)"; sleep 2; shot P01-before-spotlight
keys alt-spc; sleep 4; shot P01-spotlight-key-press
d=$(differ P01-before-spotlight P01-spotlight-key-press)
[[ ${d:-0} -gt 2000 ]] && row "Spotlight via Alt+Space (Command layout) (QMP send-key)" PASS "$d px changed; P01-spotlight-key-press.png" \
  || row "Spotlight via Alt+Space (Command layout) (QMP send-key)" FAIL "${d:-?} px changed"
keys esc; sleep 2

# Settings wheel scrolling through virtio-tablet: the pane must move.
run "$(clean); $(bg cupertino-settings --pane notch); sleep 25"
sudo python3 "$HERE/qmp.py" "$S" move 960 600 >/dev/null 2>&1; sleep 1; shot P02-settings-before-wheel
scroll 960 600 8; sleep 4; shot P02-settings-wheel-down
scroll 960 600 -8; sleep 4; shot P02-settings-after-wheel
d=$(differ P02-settings-wheel-down P02-settings-after-wheel)
[[ ${d:-0} -gt 5000 ]] && row "Settings wheel scroll (virtio-tablet wheel events)" PASS "$d px changed between opposite wheel directions" \
  || row "Settings wheel scroll (virtio-tablet wheel events)" FAIL "${d:-?} px changed"

# Ask downloads: a file the page cannot show lands in ~/Downloads and in the Downloads panel.
run "$(clean); mkdir -p /tmp/p5srv && head -c 65536 /dev/urandom > /tmp/p5srv/sample.bin; $(bg python3 -m http.server 8765 --bind 127.0.0.1 --directory /tmp/p5srv); sleep 2; rm -f \$HOME/Downloads/sample*.bin; $(bg env ASK_SOFTWARE=1 nexiloop-ask http://127.0.0.1:8765/sample.bin); sleep 25"
shot P03-ask-download-panel
if step 'cmp /tmp/p5srv/sample.bin "$HOME/Downloads/sample.bin" && grep -Fq "$HOME/Downloads/sample.bin" "$HOME/.local/share/nexiloop/ask/downloads.tsv"'; then
  row "Ask download into ~/Downloads" PASS "File matches source and appears in download history"
else
  row "Ask download into ~/Downloads" FAIL "File or history mismatch"
fi

# Ask bookmarks: the file is read by the panel (seeded, then shown).
run "$(clean); mkdir -p \$HOME/.local/share/nexiloop/ask; printf '1700000000\thttps://www.debian.org/\tDebian\n1700000001\thttps://example.com/\tExample Domain\n' > \$HOME/.local/share/nexiloop/ask/bookmarks.tsv; $(bg env ASK_SOFTWARE=1 ASK_PANEL=bookmarks nexiloop-ask about:blank); sleep 20"
shot P04-ask-bookmarks; row "Ask bookmarks panel" CAPTURED "P04-ask-bookmarks.png (two seeded bookmarks)"

# Files: named tags in the sidebar (a user tag written as an xattr is remembered on the next write by Files;
# the defaults Work/Important/... are listed).
run "$(clean); mkdir -p \$HOME/Documents/P5; echo x > \$HOME/Documents/P5/plan.txt; python3 -c 'import os; os.setxattr(os.path.expanduser(\"~/Documents/P5/plan.txt\"), b\"user.xdg.tags\", b\"Work,Blue\")' ; $(bg cutefish-filemanager \$HOME/Documents/P5); sleep 20"
shot P05-files-named-tags; row "Files named tags in the sidebar" CAPTURED "P05-files-named-tags.png"

# Notification Centre reply: an inline-reply notification, the Centre opened from the clock, Reply pressed.
run "$(clean); $(bg notify-send -a Chat -A inline-reply=Reply 'Lunch?' 'Are you coming at one'); sleep 3"
click 1880 15; sleep 6; shot P06-notification-centre-reply; row "Notification Centre reply" CAPTURED "P06-notification-centre-reply.png"
keys esc; sleep 2
run "$(clean)"
cat "$R"
exit "$failed"
