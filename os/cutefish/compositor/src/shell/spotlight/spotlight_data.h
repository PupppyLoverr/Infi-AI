// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_DATA_H_
#define CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_DATA_H_

#include <string>
#include <vector>

namespace cutefish::shell::spotlight {

// What Spotlight can do besides open things. `special` ids are handled in the shell (dark mode
// needs the current state, overview a window-manager call); the rest run `command`.
struct ActionDef {
    const char *id;
    const char *title;
    const char *keywords; // space separated, matched at half weight
    const char *glyph;    // K22 icon name
    const char *help;     // the preview's sentence
    std::vector<std::string> command;
};

inline const std::vector<ActionDef> &actionDefs()
{
    static const std::vector<ActionDef> list = {
            {"lock", "Lock Screen", "sleep display secure", "lock-keyhole-linear",
             "Locks the screen. Everything keeps running.", {"loginctl", "lock-session"}},
            {"sleep", "Sleep", "suspend standby", "moon-sleep-linear", "Suspends the computer to memory.",
             {"systemctl", "suspend"}},
            {"restart", "Restart", "reboot", "restart-linear", "Restarts the computer.", {"systemctl", "reboot"}},
            {"shutdown", "Shut Down", "power off turn off", "close-circle-linear", "Powers the computer off.",
             {"systemctl", "poweroff"}},
            {"logout", "Log Out", "sign out", "laptop-minimalistic-linear", "Ends this session.",
             {"busctl", "--user", "call", "org.cutefish.Session", "/Session", "org.cutefish.Session", "logout"}},
            {"darkmode", "Toggle Dark Mode", "appearance theme light night", "moon-bold",
             "Switches the whole desktop between the light and dark look.", {}},
            {"screenshot", "Take Screenshot", "capture screen grab snip", "scanner-linear",
             "Starts the capture toolbar: region, window or whole screen.",
             {"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot", "org.cutefish.Screenshot",
              "startCaptureMode"}},
            {"overview", "Show All Windows", "mission control exposé overview task view desktops", "layers-linear",
             "Spreads every window and desktop out so you can pick one.", {}},
            {"launchpad", "Show Launchpad", "applications grid apps", "widget-4-linear",
             "Opens the full application grid.",
             {"busctl", "--user", "call", "org.cutefish.Launchpad", "/Launchpad", "org.cutefish.Launchpad", "show"}},
            {"clipboard", "Clipboard History", "paste copied", "clipboard-text-linear",
             "Opens the clipboard history picker.", {}},
            {"island", "Open the Notch", "dynamic island tools", "layers-linear", "Expands the notch.",
             {"busctl", "--user", "call", "org.nexiloop.Island", "/Island", "org.nexiloop.Island", "expand", "s",
              "tools"}},
            {"terminal", "New Terminal Window", "shell console command line", "programming-linear",
             "Opens a Terminal window.", {"nexiloop-open-terminal"}},
            {"trash", "Empty Trash", "delete bin", "trash-bin-minimalistic-linear",
             "Permanently deletes everything in the Trash.",
             {"sh", "-c", "rm -rf ~/.local/share/Trash/files/* ~/.local/share/Trash/info/*"}},
    };
    return list;
}

// A Settings pane: `name` is what `cutefish-settings -m` takes.
struct PaneDef {
    const char *name;
    const char *title;
    const char *keywords;
    const char *glyph;
};

inline const std::vector<PaneDef> &paneDefs()
{
    static const std::vector<PaneDef> list = {
            {"wlan", "Wi-Fi", "wireless network internet password", "wi-fi-router-minimalistic-linear"},
            {"bluetooth", "Bluetooth", "wireless devices pairing headphones", "bluetooth-linear"},
            {"network", "Network", "vpn proxy hotspot internet ethernet", "wi-fi-router-minimalistic-linear"},
            {"battery", "Battery", "charge charging power health", "battery-full-linear"},
            {"general", "General", "system", "settings-linear"},
            {"appearance", "Appearance", "dark mode light accent font icons theme material glass blur", "magic-stick-3-linear"},
            {"dock", "Dock & Desktop", "dock taskbar size magnification position hide", "window-frame-linear"},
            {"display", "Display", "screen resolution scale brightness night shift refresh monitor", "display-linear"},
            {"menubar", "Menu Bar", "top bar clock", "list-linear"},
            {"background", "Wallpaper", "background picture desktop", "gallery-linear"},
            {"notifications", "Notifications", "alerts banners do not disturb focus", "bell-linear"},
            {"sound", "Sound", "volume audio output input microphone speakers", "volume-loud-linear"},
            {"privacy", "Privacy", "security location camera microphone permissions", "lock-keyhole-linear"},
            {"power", "Power", "energy sleep lid", "battery-charge-linear"},
            {"fingerprint", "Fingerprint", "biometric touch id unlock", "lock-keyhole-linear"},
            {"accounts", "Users", "accounts password login picture", "home-2-linear"},
            {"keyboard", "Keyboard", "shortcuts input layout repeat", "keyboard-linear"},
            {"mouse", "Mouse", "pointer speed scroll buttons", "settings-linear"},
            {"touchpad", "Touchpad", "gestures tap scroll natural", "settings-linear"},
            {"touchscreen", "Touchscreen", "touch gestures", "settings-linear"},
            {"about", "About", "version system info device name memory", "cpu-linear"},
            {"language", "Language & Region", "locale format translate", "settings-linear"},
            {"datetime", "Date & Time", "clock timezone time zone", "clock-circle-linear"},
            {"defaultapps", "Default Apps", "browser terminal email open with", "widget-4-linear"},
            {"softwareupdate", "Software Update", "upgrade updates install", "inbox-archive-linear"},
            {"vpn", "VPN", "network private tunnel", "wi-fi-router-minimalistic-linear"},
            {"hotcorners", "Hot Corners", "screen corners actions", "settings-linear"},
    };
    return list;
}

} // namespace cutefish::shell::spotlight

#endif
