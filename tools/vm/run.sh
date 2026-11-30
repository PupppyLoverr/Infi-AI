#!/bin/bash
# CI driver: (cached) base image, payload from this checkout, boot, collect.
set -eu
repo=$(cd "$(dirname "$0")/../.." && pwd); here=$repo/tools/vm
out=${OUT:-$PWD/out}; mkdir -p "$out/payload" "$out/shots"; cd "$out"
if [ ! -f base.qcow2 ]; then
  curl -fsSL -o base.qcow2 https://geo.mirror.pkgbuild.com/images/latest/Arch-Linux-x86_64-cloudimg.qcow2
  qemu-img resize -q base.qcow2 16G
  {
    echo '#cloud-config'; echo 'write_files:'
    for f in setup sync; do
      echo "  - path: /root/$f.sh"; echo "    permissions: '0755'"; echo "    encoding: b64"
      echo "    content: $(base64 -w0 "$here/$f.sh")"
    done
    echo 'runcmd:'; echo '  - [bash, /root/setup.sh]'
  } > user-data
  printf 'instance-id: solyra\nlocal-hostname: solyra\n' > meta-data
  cloud-localds seed.img user-data meta-data
  timeout 45m qemu-system-x86_64 -accel kvm -cpu host -m 4096 -smp 2 -display none -device virtio-vga \
    -drive file=base.qcow2,if=virtio -drive file=seed.img,if=virtio,format=raw \
    -nic user,model=virtio -serial file:setup.log -monitor none || true
  tail -2 setup.log
fi
# Payload: binaries, desktop entries, the QML shell, Hyprland config, wallpaper, scenario.
P=payload/stage; rm -rf $P; mkdir -p $P/bin $P/lib/cupertino $P/share/applications $P/share/dbus-1/services $P/share/cupertino/assets $P/share/cupertino/theme $P/wallpapers $P/fonts $P/udev
cp "$repo"/assets/fonts/geist/Geist*.ttf "$repo/assets/fonts/60-solyra-geist.conf" $P/fonts/
cp "$repo/iso/airootfs/etc/udev/rules.d/80-uinput-solyra.rules" $P/udev/
cp "${TERM_BIN:-$repo/apps/terminal/target/release/solyra-term}" $P/bin/solyra-term
files_bin="${FILES_BIN:-$repo/third-party/cupertino/target/release/cupertino-files}"
if [ -f "$files_bin" ]; then
  cp "$files_bin" $P/lib/cupertino/cupertino-files
  cp "$repo/pkg/solyra-files/solyra-files" $P/bin/solyra-files
  chmod +x $P/lib/cupertino/cupertino-files $P/bin/solyra-files
  cp -r "$repo/third-party/cupertino/data/assets/." $P/share/cupertino/assets/
  cp -r "$repo/third-party/cupertino/data/theme/." $P/share/cupertino/theme/
  cp "$repo/third-party/cupertino/crates/cupertino-files/data/dbus-1/services/org.cupertino.Files.FileManager1.service" $P/share/dbus-1/services/
fi
cp "$repo/iso/airootfs/usr/local/bin/solyra-app" $P/bin/solyra-app
cp "$repo/iso/airootfs/usr/local/bin/solyra-control" $P/bin/solyra-control
chmod +x $P/bin/solyra-app $P/bin/solyra-control
# Ask browser (thisisask.com): found and downloaded on the CI host.
python3 "$repo/tools/vm/fetch-ask.py" "$P/ask" || echo "WARN: Ask browser lookup failed"
sa_bin="${SETUPAPPLY_BIN:-$repo/crates/solyra-setup-core/target/release/solyra-setup-apply}"
[ -f "$sa_bin" ] && cp "$sa_bin" $P/bin/nexiloop-setup-apply && chmod +x $P/bin/nexiloop-setup-apply
cp "$repo/iso/airootfs/usr/local/bin/nexiloop-ai-tools" $P/bin/ && chmod +x $P/bin/nexiloop-ai-tools
mkdir -p $P/share/solyra && cp "$repo/iso/airootfs/usr/share/solyra/ai-tools.json" $P/share/solyra/
mkdir -p $P/gtk && cp -r "$repo/assets/gtk/." $P/gtk/
mkdir -p $P/skins && cp -r "$repo/iso/airootfs/usr/share/solyra/skins/." $P/skins/
settings_bin="${SETTINGS_BIN:-$repo/apps/target/release/solyra-settings}"
csettings_bin="${CSETTINGS_BIN:-$repo/third-party/cupertino/target/release/cupertino-settings}"
settingsd_bin="${SETTINGSD_BIN:-$repo/third-party/cupertino/target/release/nexiloop-settingsd}"
if [ -f "$csettings_bin" ]; then
  # System Settings is Cupertino's Settings app; the previous one stays as Classic Settings.
  cp "$csettings_bin" $P/lib/cupertino/cupertino-settings
  cp "$repo/pkg/solyra-files/solyra-settings" $P/bin/solyra-settings
  [ -f "$settingsd_bin" ] && cp "$settingsd_bin" $P/bin/nexiloop-settingsd
  vp_bin="${VPOINTER_BIN:-$repo/third-party/cupertino/target/release/nexiloop-vpointer}"
  [ -f "$vp_bin" ] && cp "$vp_bin" $P/bin/nexiloop-vpointer && chmod +x $P/bin/nexiloop-vpointer
  chmod +x $P/lib/cupertino/cupertino-settings $P/bin/solyra-settings $P/bin/nexiloop-settingsd 2>/dev/null
  printf '[Desktop Entry]\nName=System Settings\nComment=Appearance, Desktop & Dock, Wi-Fi, Bluetooth, Sound, Displays and more\nExec=solyra-settings\nIcon=preferences-system\nType=Application\nCategories=Settings;System;\nStartupWMClass=cupertino-settings\n' > $P/share/applications/solyra-settings.desktop
  if [ -f "$settings_bin" ]; then
    cp "$settings_bin" $P/bin/solyra-settings-classic; chmod +x $P/bin/solyra-settings-classic
    printf '[Desktop Entry]\nName=Classic Settings\nComment=The previous Solyra settings app (materials, notch, AI agents)\nExec=solyra-settings-classic\nIcon=preferences-system\nType=Application\nCategories=Settings;System;\nStartupWMClass=solyra-settings\n' > $P/share/applications/solyra-settings-classic.desktop
  fi
elif [ -f "$settings_bin" ]; then
  cp "$settings_bin" $P/bin/solyra-settings
  chmod +x $P/bin/solyra-settings
  printf '[Desktop Entry]\nName=System Settings\nComment=Configure Solyra appearance, Dock, Control Center, Notch, and AI agents\nExec=solyra-settings\nIcon=preferences-system\nType=Application\nCategories=Settings;System;\nStartupWMClass=solyra-settings\n' > $P/share/applications/solyra-settings.desktop
fi
# Install OpenCode Linux x64 binary on CI runner host and pack into VM payload + MCP config
oc_home="$out/oc-home"
mkdir -p "$oc_home"
if [ "${SHARD:-all}" != b ] && [ ! -x "$oc_home/.opencode/bin/opencode" ]; then
  HOME="$oc_home" curl -fsSL https://opencode.ai/install | HOME="$oc_home" bash -s -- --no-modify-path || echo "WARN: opencode host install failed"
fi
if [ -x "$oc_home/.opencode/bin/opencode" ]; then
  cp "$oc_home/.opencode/bin/opencode" $P/bin/opencode
  chmod +x $P/bin/opencode
fi
cat > $P/opencode.json <<'OC'
{
  "$schema": "https://opencode.ai/config.json",
  "mcp": {
    "solyra-control": {
      "type": "local",
      "command": ["solyra-control", "--mcp"],
      "enabled": true
    }
  }
}
OC
[ -f "$repo/iso/airootfs/usr/local/share/applications/foot.desktop" ] && cp "$repo/iso/airootfs/usr/local/share/applications/foot.desktop" $P/share/applications/foot.desktop
printf '[Desktop Entry]\nName=Terminal\nComment=Solyra Terminal\nExec=solyra-term\nIcon=utilities-terminal\nType=Application\nStartupWMClass=solyra-term\n' > $P/share/applications/solyra-term.desktop
cp "$repo/third-party/cupertino/crates/cupertino-files/data/applications/cupertino-files.desktop" $P/share/applications/solyra-files.desktop
cp -r "$repo/shell/qs" $P/qs; cp -r "$repo/shell/hypr" $P/hypr
cp "$repo/assets/wallpapers/macos27-golden-gate-4k.jpg" $P/wallpaper.jpg
cp "$repo/assets/wallpapers/solyra-dusk-1920x1200.png" $P/wallpaper.png
cp "$repo"/assets/wallpapers/*-4k.jpg "$repo/assets/wallpapers/galaxy-1920x1080.png" "$repo/assets/wallpapers/solyra-dusk-1920x1200.png" $P/wallpapers/
cp "$here/scenario.sh" "$here/hook.sh" $P/
echo "${SHARD:-all}" > $P/shard
tar -C $P -cf payload/payload.tar .
# "Play a song on the web": a page Firefox opens in the VM, the song and its
# artwork, served beside the payload. A public-domain recording when the
# runner can fetch it, else a synthesised melody.
mkdir -p payload/web && cp "$here/web/index.html" payload/web/ && cp "$here/web/cover.png" payload/web/cover.png
for u in \
  "https://commons.wikimedia.org/wiki/Special:FilePath/Erik_Satie_-_gymnopedies_-_la_1_ere._lent_et_douloureux.ogg" \
  "https://upload.wikimedia.org/wikipedia/commons/e/e3/Erik_Satie_-_gymnopedies_-_la_1_ere._lent_et_douloureux.ogg" \
  "https://archive.org/download/ErikSatieGymnopedieNo.1/Erik%20Satie%20-%20Gymnop%C3%A9die%20No.1.mp3"; do
  curl -fsSL --max-time 60 -A "Mozilla/5.0 (X11; Linux x86_64) solyra-ci" -o payload/web/song.ogg "$u" \
    && [ "$(stat -c %s payload/web/song.ogg)" -gt 100000 ] && { echo "song: $u"; break; }
  rm -f payload/web/song.ogg; echo "song: failed $u"
done
python3 "$here/web/melody.py" payload/web/song.wav
ls -la payload/web
python3 "$here/serve.py" payload shots & SRV=$!
cp base.qcow2 run.qcow2
# Prefer a virgl GPU (Hyprland's happy path); the runner has no GPU, so try a
# vgem render node with Mesa's software EGL, and fall back to plain virtio.
sudo modprobe vgem 2>/dev/null && sudo chmod 666 /dev/dri/* 2>/dev/null || true
boot() {
  ( for t in 90 200 420; do sleep $(( t - ${last:-0} )); last=$t; echo "screendump $PWD/shots/display-${t}s.ppm" | socat - UNIX-CONNECT:$PWD/mon.sock || echo "screendump at ${t}s failed"; done ) &
  timeout 26m qemu-system-x86_64 -accel kvm -cpu host -m 4096 -smp 2 $1 \
    -drive file=run.qcow2,if=virtio -nic user,model=virtio -serial file:boot.log -monitor unix:mon.sock,server,nowait
}
start=$(date +%s)
echo "GPU: virgl (egl-headless)"
boot "-device virtio-vga-gl -display egl-headless" || true
if [ $(( $(date +%s) - start )) -lt 30 ]; then
  echo "GPU: virgl unavailable here, using plain virtio-vga"
  cp base.qcow2 run.qcow2
  boot "-device virtio-vga -display none" || echo "VM ended ($?)"
fi
kill $SRV || true
rm -f run.qcow2
ls shots; cat shots/report.txt 2>/dev/null || { grep -a -A80 "solyra hook" boot.log | head -120; tail -5 boot.log; }
