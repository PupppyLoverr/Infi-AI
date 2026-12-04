#!/usr/bin/env bash
# Settings bridge test, one row per Settings pane (spec §6.12): change a setting the way Cupertino Settings does
# (its .conf/.json file or its D-Bus call), then read the Cutefish side back. Runs in the guest session with
# nexiloop-settingsd running. Prints PASS/FAIL/DIRECT/GAP rows and exits non-zero on any FAIL.
set -u
C=~/.config/cupertino; N=~/.config/nexiloop/shell.conf; CF=~/.config/cutefish
mkdir -p "$C"; fail=0
row() { printf '%-14s %-6s %s\n' "$1" "$2" "$3"; [ "$2" = FAIL ] && fail=1; }
prop() { gdbus call --session --dest "$1" --object-path "$2" --method org.freedesktop.DBus.Properties.Get "$3" "$4" 2>/dev/null; }
ini() { awk -F= -v s="[$2]" -v k="$3" '$0==s{f=1;next} /^\[/{f=0} f&&$1==k{print $2}' "$1" 2>/dev/null; }
wait_for() { for _ in $(seq 1 40); do eval "$1" && return 0; sleep 0.5; done; return 1; }  # 20 s: TCG is slow
APP="org.cutefish.Services /org/cutefish/Services/Appearance org.cutefish.Services.Appearance"

# 1 Appearance: accent purple -> Cutefish accentColor 3; dark via Session1.SetAppearance
echo "accent = purple" > $C/appearance.conf
if wait_for '[ "$(prop $APP accentColor | grep -o "[0-9]\+")" = 3 ]'; then row appearance PASS "accent purple -> org.cutefish accentColor=3"; else row appearance FAIL "accentColor=$(prop $APP accentColor)"; fi
gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.cupertino.Session1.SetAppearance dark >/dev/null
if wait_for 'prop $APP isDarkMode | grep -q true'; then row appearance PASS "Session1.SetAppearance dark -> isDarkMode=true"; else row appearance FAIL "isDarkMode=$(prop $APP isDarkMode)"; fi
gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.cupertino.Session1.SetAppearance light >/dev/null

# 2 Desktop & Dock: tile size + position -> Cutefish dock settings (written by the compositor)
printf 'tile_size = 50\nposition = bottom\nautohide = off\n' > $C/dock.conf
if wait_for 'grep -rqs "IconSize=50" $CF/'; then row desktop-dock PASS "tile_size 50 -> Dock/IconSize=50 in $(grep -rls IconSize=50 $CF/ | xargs -n1 basename)"; else row desktop-dock FAIL "$(grep -rh IconSize $CF/ 2>/dev/null)"; fi

# 3 Control Center: tiles list -> nexiloop shell.conf
echo "controls = wifi, bluetooth, focus, stage, sound, display" > $C/control-panel.conf
if wait_for '[ "$(ini $N ControlCenter Tiles)" = "wifi,bluetooth,focus,stage,sound,display" ]'; then row control-panel PASS "controls -> shell.conf [ControlCenter] Tiles"; else row control-panel FAIL "$(ini $N ControlCenter Tiles)"; fi

# 4 Menu Bar: show.focus -> shell.conf [MenuBar] ShowFocus
echo "show.focus = off" > $C/menubar.conf
if wait_for '[ "$(ini $N MenuBar ShowFocus)" = false ]'; then row menu-bar PASS "show.focus off -> shell.conf [MenuBar] ShowFocus=false"; else row menu-bar FAIL "$(ini $N MenuBar ShowFocus)"; fi

# 5 Wallpaper: compositor.json wallpaper -> Cutefish Appearance.wallpaper
W=/usr/share/backgrounds/cutefishos/nexiloop-sunset-street.jpg
printf '{ "wallpaper": "%s", "material_density": 0.5, "edge_tiling": true, "wallpaper_folders": ["/usr/share/backgrounds/cutefishos"] }\n' "$W" > $C/compositor.json
if wait_for 'prop $APP wallpaper | grep -q sunset-street'; then row wallpaper PASS "wallpaper -> org.cutefish wallpaper=$W"; else row wallpaper FAIL "$(prop $APP wallpaper)"; fi
if wait_for '[ "$(ini $N Appearance GlassLevel)" = 0.50 ]'; then row appearance PASS "Transparency (material_density 0.5) -> shell.conf GlassLevel=0.50 (glass target 0.5±0.05)"; else row appearance FAIL "GlassLevel=$(ini $N Appearance GlassLevel)"; fi

# 6 Displays: Cupertino asks org.cupertino.Displays1; nexiloop-settingsd serves it over the compositor's
# org.cutefish.DisplayConfig1. Round trip: the last display's scale to 1.5 and back.
DSP="gdbus call --session --dest org.cupertino.Displays1 --object-path /org/cupertino/Displays1 --method org.cupertino.Displays1"
wait_for 'list=$($DSP.ListDisplays 2>/dev/null); [ -n "$list" ]'
conns=$(echo "$list" | grep -o "('[A-Za-z]*-[0-9]*'" | tr -d "('" | tr '\n' ' ')
last=${conns##* }; [ -z "$last" ] && last=$(echo $conns | awk '{print $NF}')
if [ -z "$conns" ]; then row displays FAIL "Displays1.ListDisplays: ${list:-no answer}"
else
  scale_of() { $DSP.ListDisplays | python3 -c "import re,sys; s=sys.stdin.read(); m=re.search(r\"'$1', '[^']*', \w+, -?\d+, -?\d+, \d+, \d+, (?:uint32 )?\d+, ([\d.]+)\", s); print(m.group(1) if m else '')"; }
  before=$(scale_of $last); $DSP.SetScale "$last" 1.5 >/dev/null
  if wait_for '[ "$(scale_of $last)" = 1.5 ]'; then row displays PASS "Displays1 lists [$conns]; SetScale $last 1.5 -> compositor scale 1.5 (was $before)"; else row displays FAIL "SetScale $last 1.5 -> $(scale_of $last)"; fi
  $DSP.SetScale "$last" "${before:-1.0}" >/dev/null
fi

# 7-10 Wi-Fi, Bluetooth, Sound, Battery: Cupertino falls back to the same system services Cutefish uses
if nmcli -t general status >/dev/null 2>&1; then row wifi DIRECT "NetworkManager answers ($(nmcli -t -f STATE general))"; else row wifi FAIL "NetworkManager not reachable"; fi
ad=$(bluetoothctl list 2>/dev/null | head -3 | tr '\n' ';')
if [ -n "$ad" ]; then row bluetooth DIRECT "BlueZ adapters: $ad"; elif busctl --system status org.bluez >/dev/null 2>&1; then row bluetooth GAP "BlueZ answers but no adapter (in the VM: modprobe hci_vhci; btvirt -l2)"; else row bluetooth GAP "BlueZ not running"; fi
if wpctl status >/dev/null 2>&1 || pactl info >/dev/null 2>&1; then row sound DIRECT "PipeWire answers"; else row sound GAP "no PipeWire session in the VM"; fi
echo "display_sleep_ac = 15" > $C/power.conf
if wait_for 'grep -qs "ACScreenOff=900" $CF/services.conf'; then row battery PASS "display_sleep_ac 15 min -> services.conf Power/ACScreenOff=900"; else row battery FAIL "$(grep -h ScreenOff $CF/services.conf 2>/dev/null)"; fi
echo "display_sleep_ac = never" > $C/power.conf

# 11 Accessibility: Session1.SetAccessibility reduce_transparency -> Cutefish reduceTransparency + materials normal
gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.cupertino.Session1.SetAccessibility reduce_transparency on >/dev/null
if wait_for 'prop $APP reduceTransparency | grep -q true'; then row accessibility PASS "reduce_transparency -> reduceTransparency=true, Material=$(ini $N Appearance Material)"; else row accessibility FAIL "$(prop $APP reduceTransparency)"; fi
gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.cupertino.Session1.SetAccessibility reduce_transparency off >/dev/null
echo "material = glass" >> $C/appearance.conf

# 12 Lock Screen: layout -> shell.conf [Lock] Layout (lockLayout IPC source)
echo "layout = depth" > $C/lock.conf
if wait_for '[ "$(ini $N Lock Layout)" = depth ]'; then row lock-screen PASS "layout depth -> shell.conf [Lock] Layout=depth"; else row lock-screen FAIL "$(ini $N Lock Layout)"; fi

# 13/14 Notifications + Focus: NotificationCenter1.SetDoNotDisturb -> org.cutefish.Notification doNotDisturb
gdbus call --session --dest org.cupertino.NotificationCenter1 --object-path /org/cupertino/NotificationCenter1 --method org.cupertino.NotificationCenter1.SetDoNotDisturb true >/dev/null
if wait_for 'prop org.cutefish.Notification /Notification org.cutefish.Notification doNotDisturb | grep -q true'; then row notifications PASS "SetDoNotDisturb true -> org.cutefish.Notification doNotDisturb=true"; else row notifications FAIL "$(prop org.cutefish.Notification /Notification org.cutefish.Notification doNotDisturb)"; fi
gdbus call --session --dest org.cupertino.NotificationCenter1 --object-path /org/cupertino/NotificationCenter1 --method org.cupertino.NotificationCenter1.SetDoNotDisturb false >/dev/null
echo "focus_allowed = org.example.Chat" >> $C/notifications.conf
if wait_for 'prop org.cutefish.Notification /Notification org.cutefish.Notification focusAllowed | grep -q org.example.Chat'; then row focus PASS "notifications.conf focus_allowed -> org.cutefish.Notification focusAllowed"; else row focus FAIL "$(prop org.cutefish.Notification /Notification org.cutefish.Notification focusAllowed)"; fi

# 15 Keyboard / 16 General
KB="org.cutefish.Keyboard1 /org/cutefish/Keyboard1 org.cutefish.Keyboard1"
printf 'repeat_delay = 250\nrepeat_interval = 30\n' > $C/keyboard.conf
if wait_for 'prop $KB repeatDelay | grep -q "<250>" && prop $KB repeatInterval | grep -q "<30>"'; then row keyboard PASS "keyboard.conf repeat 250/30 ms -> org.cutefish.Keyboard1 repeatDelay=250 repeatInterval=30"; else row keyboard FAIL "repeatDelay=$(prop $KB repeatDelay) repeatInterval=$(prop $KB repeatInterval)"; fi
printf 'input_sources = de(nodeadkeys), us\n' > $C/keyboard.conf
if wait_for 'prop $KB layout | grep -q "de-nodeadkeys"'; then row keyboard-layout PASS "input_sources de(nodeadkeys) -> org.cutefish.Keyboard1 layout=de-nodeadkeys"; else row keyboard-layout FAIL "layout=$(prop $KB layout)"; fi
printf 'repeat_delay = 500\nrepeat_interval = 83\ninput_sources = us\n' > $C/keyboard.conf
if gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.freedesktop.DBus.Properties.Get org.cupertino.Session1 Appearance >/dev/null; then row general PASS "General/About read through Session1 (Appearance=$(gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.freedesktop.DBus.Properties.Get org.cupertino.Session1 Appearance))"; else row general FAIL "Session1 not answering"; fi
exit $fail
