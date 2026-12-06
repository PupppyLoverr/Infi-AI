#!/bin/bash
# notch-gates-vm.sh: the VM half of the notch gates G2 (RAM), G3 (frame time) and G4 (idle wake-ups).
# The island is hosted in the compositor (F1), so G2 is the compositor's PSS delta and G4 counts
# island repaints while idle (the compositor's own CPU under TCG + llvmpipe is reported, not judged).
# Writes /workspace/infi-ai-out/evidence/notch-gates-vm.txt.
HERE="$(cd "$(dirname "$0")" && pwd)"; SH=/workspace/infi-ai-vmshare
OUT=/workspace/infi-ai-out/evidence/notch-gates-vm.txt
g() { timeout 400 python3 "$HERE/vmstep.py" "$SH" "gates-$$-$RANDOM" "$1" 380; }
isl() { echo "busctl --user call org.nexiloop.Island /Island org.nexiloop.Island $(printf '%q ' "$@")"; }
P='C=$(pgrep -o cutefish-compos)'
pss() { echo "$P; for i in 1 2 3; do awk '/^Pss:/{print \$2}' /proc/\$C/smaps_rollup; sleep 5; done | sort -n | sed -n 2p; $MEM"; }
# The compositor's own account (org.cutefish.WindowDebug1 MemoryStats): heap, GL textures, Skia.
MEM='busctl --user call org.cutefish.WindowDebug1 /org/cutefish/WindowDebug1 org.cutefish.WindowDebug1 MemoryStats 2>/dev/null | tr "\"" "\n" | grep -E "^(heap|gl textures|gl owned by (panel|glass)|cpu (textures|render buffers|scanout buffers|owned by (panel|glass))|skia)" | sed "s/^/    /"'
{
echo "== notch gates, VM half ($(date '+%Y-%m-%d %H:%M %Z'))"
echo "-- G2 idle: island collapsed, media paused, 60 s idle; compositor PSS kB (median of 3)"
g "playerctl -p mpv pause 2>/dev/null; pkill -x cupertino-setti; $(isl collapse); sleep 60; $(pss)"
echo "-- G4 idle: island repaints and compositor CPU over 60 s idle"
g "$P; J0=\$(journalctl --user -b -o cat _PID=\$C | grep -c island-timing); T0=\$(awk '{print \$14+\$15}' /proc/\$C/stat); sleep 60; T1=\$(awk '{print \$14+\$15}' /proc/\$C/stat); J1=\$(journalctl --user -b -o cat _PID=\$C | grep -c island-timing); echo \"island repaints in 60 s idle: \$((J1-J0))\"; echo \"compositor CPU over 60 s: \$(( (T1-T0) * 100 / (60 * \$(getconf CLK_TCK)) ))% of one core (whole desktop, llvmpipe under TCG)\""
echo "-- G2 peak: media expanded (art, lyrics, queue), then dashboard, then shelf; compositor PSS kB"
g "systemctl --user is-active -q notch-mpv || systemd-run --user --unit=notch-mpv mpv --no-video --loop-playlist \$HOME/Music/Demo/*.mp3; for i in \$(seq 30); do playerctl -p mpv status >/dev/null 2>&1 && break; sleep 1; done; playerctl -p mpv play; $(isl expand s media:lyrics); sleep 15; echo -n 'media+lyrics: '; $(pss)"
g "$(isl expand s media:queue); sleep 10; echo -n 'media+queue: '; $(pss)"
g "$(isl expand s home); sleep 15; echo -n 'dashboard: '; $(pss)"
g "for f in Hills.jpg Coast.jpg Keynote_Deck.pdf Notes.md; do $(isl shelfAdd s) \$HOME/Desktop/ShelfDemo/\$f; done; $(isl expand s shelf); sleep 15; echo -n 'shelf (4 previews): '; $(pss)"
g "$(isl collapse); playerctl -p mpv pause; sleep 30; echo -n 'collapsed again after 30 s: '; $(pss)"
echo "-- G3 frame time: island-timing log (paint_ms per frame, CPU raster)"
g "$P; journalctl --user -b -o cat _PID=\$C | grep island-timing > /mnt/share/g3-timing.txt; journalctl --user -b -o cat _PID=\$C | grep island-trim | tail -3; wc -l < /mnt/share/g3-timing.txt"
python3 - <<'PY'
import re, collections
d = collections.defaultdict(list)
parts = collections.defaultdict(lambda: collections.defaultdict(list))
for l in open('/workspace/infi-ai-vmshare/g3-timing.txt'):
    m = re.search(r'state=(\S+) anim=(\S+) paint_ms=([\d.]+)(.*)', l)
    if m:
        k = m[1] + (' animating' if float(m[2]) < 1 else '')
        d[k].append(float(m[3]))
        for n, v in re.findall(r'(\w[\w.]*)=([\d.]+)', m[4]):
            parts[k][n].append(float(v))
for k, v in sorted(d.items()):
    v.sort()
    print(f"{k:22s} frames={len(v):5d} median={v[len(v)//2]:.2f} p95={v[int(len(v)*.95)]:.2f} max={v[-1]:.2f} ms  over 8 ms: {sum(x > 8 for x in v)}")
    if parts[k]:
        print("    " + "  ".join(f"{n} {sorted(x)[len(x)//2]:.2f}" for n, x in sorted(parts[k].items())))
PY
} > "$OUT" 2>&1
cat "$OUT"
