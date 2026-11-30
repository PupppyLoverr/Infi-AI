#!/usr/bin/env python3
"""Build the nexiloopOS night report: report/index.html + report/shots/*.jpg.
Usage: build_report.py OUTDIR SRC1 [SRC2 ...]  (sources in priority order)."""
import glob, html, json, os, shutil, sys

out, srcs = sys.argv[1], sys.argv[2:]
os.makedirs(os.path.join(out, "shots"), exist_ok=True)

def find(name):
    for s in srcs:
        p = os.path.join(s, name)
        if os.path.exists(p):
            return p
    return None

G = [
 ("install", "Install, first boot and Setup", "The installer writes the disk in 22.1 s; the installed system boots straight into the first-run Setup Assistant.", [
   ("installed-boot-f020.jpg", "Installed disk: firmware hands over to systemd-boot"),
   ("installed-boot-f120.jpg", "First boot: Setup opens with the finalised greeting"),
   ("boot-150s.jpg", "Live ISO desktop after boot"),
   ("34a-setup-hello.jpg", "Setup: hello"), ("34b01-setup-language.jpg", "Language & Region"),
   ("34b02-setup-accessibility.jpg", "Accessibility"), ("34b03-setup-wifi.jpg", "Wi-Fi"),
   ("34b04-setup-migrate.jpg", "Transfer your files"), ("34b05-setup-terms.jpg", "Terms"),
   ("34b06-setup-account.jpg", "Account"), ("34b07-setup-ade.jpg", "AI development environments"),
   ("34b08-setup-cli.jpg", "Terminal agents (harnesses)"), ("34b09-setup-timezone.jpg", "Time zone"),
   ("34b10-setup-analytics.jpg", "Analytics"), ("34b11-setup-focus.jpg", "Focus"),
   ("34b12-setup-look.jpg", "Choose your look"), ("34b13-setup-browser.jpg", "Default browser"),
   ("34b14-setup-finish.jpg", "All set"), ("34c-setup-done.jpg", "Desktop after Setup")]),
 ("greetings", "Startup greetings", "All 19 rotate in turn at install, boot and login; greeting 0 is the finalised one.", [
   ("%s-greeting.jpg" % ("33g%02d" % i), "Greeting %d" % i) for i in range(19)]),
 ("desktop", "Desktop, top bar and dock", "macOS 27 metrics: 30 px bar, Inter, dock cells 3.2% of screen width.", [
   ("01-desktop-idle-notch.jpg", "Idle desktop"), ("35m-menu-logo.jpg", "nL menu"),
   ("35m-menu-app.jpg", "App menu"), ("35m-menu-file.jpg", "File"), ("35m-menu-edit.jpg", "Edit"),
   ("35m-menu-view.jpg", "View"), ("35m-menu-go.jpg", "Go"), ("35m-menu-window.jpg", "Window (with Stage Manager)"),
   ("35m-menu-help.jpg", "Help"), ("35m-menu-battery.jpg", "Battery"), ("18-wifi-menu.jpg", "Wi-Fi"),
   ("18b-focus-menu.jpg", "Focus"), ("27f-cutefish-bar-compact.jpg", "Compact bar"),
   ("15c-dock-minimized.jpg", "Dock: minimised window"), ("15d-dock-downloads-stack.jpg", "Dock: Downloads stack"),
   ("15e-dock-magnified-hover.jpg", "Dock hover (magnify off by default)"), ("26a-layout-unity.jpg", "Side dock layout"),
   ("26b-layout-taskbar.jpg", "Taskbar layout"), ("35w-desktop-widgets.jpg", "Desktop widgets (dimmed while a window is open)")]),
 ("notch", "Notch", "Every notch screen, idle to approval.", [
   ("02-notch-live-activity.jpg", "Live activity"), ("03-island-media.jpg", "Music"), ("03b-island-media-queue.jpg", "Queue"),
   ("17e-web-song-notch-lyrics.jpg", "Lyrics"), ("04-island-clipboard.jpg", "Clipboard"), ("05-island-shelf.jpg", "Shelf"),
   ("05b-island-shelf-compressed-toast.jpg", "Shelf: compressed"), ("06-island-tools.jpg", "Tools"), ("06a-island-calendar.jpg", "Calendar"),
   ("06b-island-notchface.jpg", "Notch face"), ("06c-island-widgets-3col.jpg", "Widgets"), ("06d-island-widgets-customizer.jpg", "Widget customiser"),
   ("06e-island-pomodoro.jpg", "Pomodoro"), ("06f-island-storage-cleaner.jpg", "Storage cleaner"), ("06g-island-audio-mixer.jpg", "Audio mixer"),
   ("06h-island-ai-usage.jpg", "AI usage"), ("07-hud-volume.jpg", "Volume HUD"), ("07c-tri-island-three-activities.jpg", "Three activities"),
   ("07d-recording-activity.jpg", "Recording"), ("07e-hud-airpods-battery-ring.jpg", "AirPods battery"), ("07g-reply-from-island.jpg", "Reply"),
   ("27g-notch-priority5-approval.jpg", "Agent approval")]),
 ("cc", "Control Center and materials", "Glass measured at 0.48 between the two audited branches (target 0.5).", [
   ("09-control-center.jpg", "Control Center (Glass)"), ("21b-cc-wifi-detail.jpg", "Wi-Fi detail"), ("21c-cc-edit.jpg", "Edit controls"),
   ("27e-cc-appearance-detail.jpg", "Appearance"), ("27b-mode-normal-control-center.jpg", "Normal"), ("27d-mode-acrylic-control-center.jpg", "Acrylic"),
   ("19a-glass-alpine-4k.jpg", "Glass on Alpine"), ("19b-glass-liquid-4k.jpg", "Glass on Liquid"), ("19e-glass-galaxy.jpg", "Glass on Galaxy"),
   ("19g-glass-cupertino-lake.jpg", "Glass on Lake")]),
 ("windows", "Windows: snap, split, resize, Stage Manager", "", [
   ("11-snap-layouts.jpg", "Snap Layouts"), ("35s1-split-view-snapped.jpg", "Split view: snapped halves"),
   ("35s2-split-view-tiled.jpg", "Split view: tiled"), ("35r1-window-large.jpg", "Resize: large"),
   ("35r2-window-medium.jpg", "Resize: medium"), ("35r3-window-small.jpg", "Resize: small"),
   ("35g1-stage-manager.jpg", "Stage Manager"), ("12b-mission-control.jpg", "Mission Control"),
   ("24b-switcher.jpg", "App switcher"), ("31-gtk4-traffic-lights.jpg", "GTK app with traffic lights")]),
 ("system", "Spotlight, notifications, lock, tools", "", [
   ("08-spotlight.jpg", "Spotlight"), ("08b-spotlight-results.jpg", "Spotlight results"), ("10-notification.jpg", "Notification"),
   ("10b-notification-center.jpg", "Notification Center"), ("16a-lock-screen-full-art-depth.jpg", "Lock: art depth"),
   ("16b-lock-screen-live-lyrics.jpg", "Lock: lyrics"), ("16c-lock-screen-playing-next.jpg", "Lock: up next"),
   ("16d-lock-screen-signin-page.jpg", "Sign-in"), ("24c-screenshot-tool.jpg", "Screenshot tool"), ("24a-logout-panel.jpg", "Shut down")]),
 ("settings", "System Settings", "Cupertino's Settings app, wired to the shell through nexiloop-settingsd.", [
   ("27s%02d-settings-%s.jpg" % (i, n), n.replace("-", " ").capitalize()) for i, n in enumerate(
   ["appearance", "desktop-dock", "control-panel", "menu-bar", "wallpaper", "displays", "wifi", "bluetooth",
    "sound", "battery", "accessibility", "lock-screen", "notifications", "focus", "keyboard", "general"], 1)]),
 ("apps", "Finder and Terminal", "", [
   ("15b-finder.jpg", "Finder: icons"), ("22b-finder-list.jpg", "List"), ("22c-finder-columns.jpg", "Columns"),
   ("22d-finder-gallery.jpg", "Gallery"), ("12-terminal.jpg", "Terminal"), ("23b-terminal-agent.jpg", "Terminal: Agent mode"),
   ("35t1-terminal-split-panes.jpg", "Terminal: split panes"), ("35t2-terminal-command-panel.jpg", "Terminal: command panel"),
   ("35t3-terminal-new-tab.jpg", "Terminal: new tab")]),
 ("agents", "Agents restyle and control the desktop", "No rebuild: look tokens, hidden elements and decoration scenes change live.", [
   ("29a-forest-notch-only.jpg", "Forest on the notch"), ("29b-forest-everywhere.jpg", "Forest everywhere"),
   ("29c-forest-control-center.jpg", "Forest + Control Center"), ("29d-dock-trash-hidden-tinted.jpg", "Agent asks before hiding Trash"),
   ("29e-look-reset.jpg", "Reset"), ("30b-agent-desktop-inside.jpg", "Isolated Agent Desktop")]),
]

SKIP=set(filter(None, __import__("os").environ.get("SKIP","").split(",")))
groups, missing, n = [], [], 0
for gid, title, note, items in G:
    shots = []
    for name, cap in items:
        p = None if name in SKIP else find(name)
        if not p:
            missing.append(name); continue
        shutil.copy(p, os.path.join(out, "shots", name)); n += 1
        shots.append({"f": "shots/" + name, "c": cap})
    if shots:
        groups.append({"id": gid, "t": title, "n": note, "s": shots})
tpl = open(os.path.join(os.path.dirname(__file__), "report_tpl.html")).read()
open(os.path.join(out, "index.html"), "w").write(tpl.replace("/*GROUPS*/[]", json.dumps(groups)))
print("shots", n, "missing", len(missing), missing)
