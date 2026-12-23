#!/usr/bin/env bash
# ci-iso-run.sh ISO OUTDIR [scenario-set ...]: hosted-CI run of Grok's scenario harness against the
# live ISO (plan P1.2). Boots the ISO under KVM (TCG if /dev/kvm is missing) with the kernel
# arguments nexiloop.ci (9p scenario share + guest agent in the live session) and nexiloop.probe
# (measurements on the serial port, answered by tools/ci/vm-driver.py), then runs the scenario
# scripts into OUTDIR/shots/<set>/, and finally lets the probe do its ten-app stage.
#   sets: grub boot fixtures p5 surfaces notch notch-upg lock w traffic (default: all of them)
# Uses /workspace/infi-ai-vm and /workspace/infi-ai-vmshare (symlinks into OUTDIR), the paths the
# scenario scripts default to. Never run this on a box where those paths belong to another VM.
set -uo pipefail
ISO="$(realpath "${1:?iso}")"; OUT="$(realpath -m "${2:?outdir}")"; shift 2
SETS="${*:-grub boot fixtures p5 surfaces notch notch-upg lock w traffic}"
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../.." && pwd)"
mkdir -p "$OUT/vm" "$OUT/share/bin" "$OUT/shots"
# The live user and hosted runner can have different numeric UIDs on 9p.
chmod 700 "$OUT"
mkdir -p "$OUT/share"/{queue,done,shots}
chmod 777 "$OUT/share"/{queue,done,shots}
for l in infi-ai-vm:vm infi-ai-vmshare:share infi-ai-screens:shots; do
  link=/workspace/${l%%:*}
  if [[ -e "$link" && ! -L "$link" ]]; then echo "$link exists and is not ours; refusing" >&2; exit 1; fi
  sudo mkdir -p /workspace; sudo ln -sfn "$OUT/${l#*:}" "$link"
done
export VMWORK=/workspace/infi-ai-vm SH=/workspace/infi-ai-vmshare
install -m755 "$HERE/nxctl" "$OUT/share/bin/nxctl"; cp "$HERE/conf.py" "$OUT/share/conf.py"
ACCEL=(-accel tcg,thread=multi -cpu max); [[ -w /dev/kvm ]] && ACCEL=(-accel kvm -cpu host)
# GPU=virgl (plan P5 memory budgets, on dispatch): a 3D virtio GPU rendered by the host through EGL, so the
# guest compositor takes its GPU path instead of llvmpipe. Default: plain virtio-vga (llvmpipe in the guest).
GPU_ARGS=(-device virtio-vga,id=gpu0,xres=1920,yres=1080 -display none)
[[ "${GPU:-llvmpipe}" == virgl ]] && GPU_ARGS=(-device virtio-vga-gl,id=gpu0,xres=1920,yres=1080 -display egl-headless${RENDERNODE:+,rendernode=$RENDERNODE})
log() { echo "[$(date -u +%H:%M:%S)] $*"; }
# GRUB menu: boot the ISO's own boot loader for a few seconds.
if [[ " $SETS " == *" grub "* ]]; then
  qemu-system-x86_64 "${ACCEL[@]}" -m 2048 -smp 2 -cdrom "$ISO" -boot d -device virtio-vga,xres=1920,yres=1080 \
    -display none -qmp unix:"$OUT/vm/grub.sock",server,nowait & g=$!
  sleep 8; sudo python3 "$HERE/qmp.py" "$OUT/vm/grub.sock" screendump "$OUT/shots/B01-grub.png" || true
  kill $g; wait $g 2>/dev/null
fi
mkdir -p "$OUT/k"; (cd "$OUT/k" && bsdtar -xf "$ISO" 'live/vmlinuz*' 'live/initrd.img*')
APPEND="boot=live components quiet splash loglevel=3 plymouth.force-scale=1 username=nexi user-fullname=nexiloop hostname=nexiloop nouveau.atomic=1 nexiloop.ci nexiloop.probe"
rm -f "$OUT/vm/serial.log" "$OUT/share/agent-ready" "$OUT/share/probe-apps"
qemu-system-x86_64 "${ACCEL[@]}" -smp 4 -m "${VM_MEM:-6144}" \
  -kernel "$OUT/k/live/vmlinuz" -initrd "$OUT/k/live/initrd.img" -append "$APPEND" -cdrom "$ISO" \
  "${GPU_ARGS[@]}" \
  -device virtio-keyboard-pci -device virtio-tablet-pci \
  -virtfs local,path="$OUT/share",mount_tag=share,security_model=none,id=share \
  -audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0 \
  -nic user,model=virtio-net-pci -qmp unix:"$OUT/vm/qmp.sock",server,nowait \
  -qmp unix:"$OUT/vm/qmp-driver.sock",server,nowait \
  -serial file:"$OUT/vm/serial.log" > "$OUT/vm/qemu.log" 2>&1 & QPID=$!
echo $QPID > "$OUT/vm/qemu.pid"
start=$(date +%s)
sleep 3
# The probe driver keeps its QMP connection open, and QEMU serves one client per socket: it gets its own.
python3 "$REPO/tools/ci/vm-driver.py" "$OUT/vm/serial.log" "$OUT/vm/qmp-driver.sock" "$OUT/shots/probe" > "$OUT/vm/driver.log" 2>&1 & DRV=$!
# Boot frames (Plymouth greeting), every 4 s until the guest agent is up.
mkdir -p "$OUT/shots/boot-frames"; n=0
while ! [[ -f "$OUT/share/agent-ready" ]]; do
  kill -0 $QPID 2>/dev/null || { log "qemu exited"; break; }
  t=$(( $(date +%s) - start )); (( t > ${BOOT_TIMEOUT:-900} )) && { log "no guest agent after $t s"; break; }
  if [[ " $SETS " == *" boot "* ]] && (( n < 60 )); then
    sudo timeout 20 python3 "$HERE/qmp.py" "$OUT/vm/qmp.sock" screendump "$OUT/shots/boot-frames/f$(printf %04d $t).png" >/dev/null 2>&1; n=$((n + 1))
  fi
  sleep 4
done
sudo chown -R "$(id -u):$(id -g)" "$OUT/shots" 2>/dev/null
failed=0
if [[ -f "$OUT/share/agent-ready" ]]; then
  echo "desktop_s=$(( $(cat "$OUT/share/agent-ready") - start ))" > "$OUT/boot-time.txt"
  log "guest agent ready after $(( $(date +%s) - start )) s"; sleep 20
  SHOTS="$OUT/shots" bash "$HERE/vmshot.sh" B02-live-desktop >/dev/null || failed=1
  if ! python3 "$HERE/vmstep.py" "$SH" desktop-ready 'pkill -x cutefish-instal || :; sleep 2; ! pgrep -x cutefish-instal' 30; then
    log "Guest command channel or installer dismissal failed"
    failed=1
    SETS=
  fi
  for s in $SETS; do
    case $s in grub|boot) continue ;; esac
    log "== $s"
    case $s in
      fixtures)
        python3 "$HERE/vmstep.py" "$SH" packages '
          set -e
          sudo -n timeout -k 5 60 apt-get update -qq -o Acquire::Retries=0 -o Acquire::http::Timeout=15
          sudo -n DEBIAN_FRONTEND=noninteractive timeout -k 5 180 apt-get -o Acquire::Retries=0 -o Acquire::http::Timeout=15 install -y -q --no-install-recommends mpv mpv-mpris playerctl attr gtk-3-examples zenity qt6ct x11-apps' 270 &&
          timeout 900 bash "$HERE/notch-fixtures.sh" ;;
      notch) SHOTS="$OUT/shots/notch" timeout 3600 bash "$HERE/notch-scenarios.sh" all &&
               test -s "$OUT/shots/notch/G6-dock-after.png" ;;
      notch-upg) SHOTS="$OUT/shots/notch-upg" timeout 1800 bash "$HERE/notch-upg-scenarios.sh" all ;;
      lock) SHOTS="$OUT/shots/lock" timeout 2400 bash "$HERE/lock-scenarios.sh" all ;;
      w) SHOTS="$OUT/shots/w" timeout 1800 bash "$HERE/w-scenarios.sh" all ;;
      traffic) SHOTS="$OUT/shots/traffic" MIN=8 MAX=60 timeout 1800 bash "$HERE/traffic-lights-scenarios.sh" all ;;
      surfaces) SHOTS="$OUT/shots/surfaces" timeout 2400 bash "$HERE/surface-scenarios.sh" all ;;
      p5) SHOTS="$OUT/shots/p5" timeout 1200 bash "$HERE/p5-scenarios.sh" ;;
      *) "$HERE/$s" ;;  # any other scenario script by name
    esac > "$OUT/scenario-$s.log" 2>&1
    rc=$?
    (( rc == 0 )) || failed=1
    log "$s exit $rc ($(find "$OUT/shots" -name '*.png' | wc -l) shots so far)"
  done
fi
touch "$OUT/share/probe-apps"
for _ in $(seq 150); do grep -aq 'NXP done' "$OUT/vm/serial.log" 2>/dev/null && break; kill -0 $QPID 2>/dev/null || break; sleep 4; done
grep -a '^NXP' "$OUT/vm/serial.log" > "$OUT/nxp.txt" || true
sudo python3 "$HERE/qmp.py" "$OUT/vm/qmp.sock" quit >/dev/null 2>&1 || kill $QPID 2>/dev/null
wait $QPID 2>/dev/null; kill $DRV 2>/dev/null
sudo chown -R "$(id -u):$(id -g)" "$OUT" 2>/dev/null
log "shots: $(find "$OUT/shots" -name '*.p[np]m' -o -name '*.png' | wc -l)"
[[ -f "$OUT/share/agent-ready" && $failed == 0 ]]
