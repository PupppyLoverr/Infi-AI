import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Services.SystemTray
import Quickshell.Services.UPower
import Quickshell.Widgets

// Solyra Top Bar — designed with Cutefish OS proportions and interactions
// (MenuBarWindow kHeight = 32 px standard / 26 px compact, pill hover/active
// items, native Recording & Agent-Control Stop badges, crisp status cluster),
// integrated directly into Solyra's shared 3-mode material system
// (Normal | Acrylic | Glass) via Theme.effectiveAppearance("topBar").
PanelWindow {
    id: bar
    property var screenModel
    property var shell
    screen: screenModel
    readonly property string mode: Theme.effectiveAppearance("topBar")
    readonly property bool isNormal: mode === "normal"
    readonly property bool isAcrylic: mode === "acrylic"
    readonly property bool isGlass: mode === "glass"
    readonly property bool isCompact: Theme.barStyle === "compact"
    readonly property int barH: isCompact ? 26 : 32

    visible: Theme.layoutStyle !== "taskbar" && Theme.barStyle !== "hidden"
    anchors { top: true; left: true; right: true }
    implicitHeight: barH
    exclusiveZone: visible ? barH : 0
    color: "transparent"
    WlrLayershell.namespace: Theme.layerNamespace("solyra-bar", "topBar")

    readonly property var active: ToplevelManager.activeToplevel
    readonly property string appId: active ? (active.appId || "") : ""
    readonly property string appName: {
        if (!active) return "Finder"
        const known = { "solyra-files": "Finder", "solyra-term": "Terminal", "solyra-settings": "System Settings", "mpv": "Music", "firefox": "Firefox" }
        if (known[appId]) return known[appId]
        const e = DesktopEntries.heuristicLookup(appId)
        return e ? e.name : (appId || "nexiloopOS")
    }
    readonly property color barInk: Theme.tok("topBar", "ink", (isNormal && !Theme.dark) ? "#1d1d1f" : "#ffffff")
    readonly property color pillHover: (isNormal && !Theme.dark) ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.14)
    readonly property color pillActive: (isNormal && !Theme.dark) ? Qt.rgba(0, 0, 0, 0.14) : Qt.rgba(1, 1, 1, 0.22)
    readonly property int pillH: Math.max(20, barH - 6)

    // Each app's own menus (real actions via shell.menuAction).
    readonly property var editMenu: ["Edit", [["Undo", "key:ctrl+z", "⌃Z"], ["Redo", "key:ctrl+shift+z", "⇧⌃Z"], ["-"], ["Cut", "key:ctrl+x", "⌃X"], ["Copy", "key:ctrl+c", "⌃C"], ["Paste", "key:ctrl+v", "⌃V"], ["Select All", "key:ctrl+a", "⌃A"]]]
    readonly property var windowMenu: ["Window", [["Minimise", "minimize", "⌘M"], ["Zoom", "maximize"], ["Float / Tile", "float"], ["Snap Layouts…", "snap", "⌘Z"], ["-"], ["Mission Control", "overview", "⌘↑"], ["Auto-arrange Windows", "arrange"], ["Stage Manager", "stage"]]]
    readonly property var helpMenu: ["Help", [["Keyboard Shortcuts", "help"], ["About nexiloopOS", "about"]]]
    readonly property var appMenus: {
        if (isCompact) return []
        if (appId === "solyra-term") return [
            ["Shell", [["New Tab", "key:ctrl+shift+t", "⇧⌃T"], ["New Window", "new"], ["-"], ["Split Right", "key:ctrl+shift+d", "⇧⌃D"], ["Split Down", "key:ctrl+shift+e", "⇧⌃E"], ["-"], ["Close Tab", "key:ctrl+shift+w", "⇧⌃W"]]],
            ["Edit", [["Copy", "key:ctrl+shift+c", "⇧⌃C"], ["Paste", "key:ctrl+shift+v", "⇧⌃V"], ["Find…", "key:ctrl+shift+f", "⇧⌃F"]]],
            ["View", [["Command Palette", "key:ctrl+k", "⌃K"], ["Bigger", "key:ctrl+equal", "⌃+"], ["Smaller", "key:ctrl+minus", "⌃−"], ["-"], ["Enter Full Screen", "fullscreen"]]],
            windowMenu, helpMenu]
        if (appId === "firefox") return [
            ["File", [["New Tab", "key:ctrl+t", "⌃T"], ["New Window", "key:ctrl+n", "⌃N"], ["Open Location…", "key:ctrl+l", "⌃L"], ["-"], ["Close Tab", "key:ctrl+w", "⌃W"]]],
            editMenu,
            ["View", [["Reload Page", "key:ctrl+r", "⌃R"], ["Zoom In", "key:ctrl+equal", "⌃+"], ["Zoom Out", "key:ctrl+minus", "⌃−"], ["-"], ["Enter Full Screen", "fullscreen"]]],
            ["History", [["Back", "key:alt+Left", "⌥←"], ["Forward", "key:alt+Right", "⌥→"], ["Show All History", "key:ctrl+h", "⌃H"]]],
            ["Bookmarks", [["Bookmark This Page", "key:ctrl+d", "⌃D"], ["Show All Bookmarks", "key:ctrl+shift+o", "⇧⌃O"]]],
            windowMenu, helpMenu]
        if (appId === "mpv") return [
            ["File", [["Close Window", "close"]]],
            ["Song", [["Play / Pause", "media:play-pause", "Space"], ["Next", "media:next"], ["Previous", "media:previous"]]],
            ["Controls", [["Play / Pause", "media:play-pause"], ["Next", "media:next"], ["Previous", "media:previous"], ["-"], ["Increase Volume", "volume:up"], ["Decrease Volume", "volume:down"]]],
            ["View", [["Enter Full Screen", "fullscreen"]]],
            windowMenu, helpMenu]
        return [
            ["File", [["New Finder Window", "go:home", "⌘E"], ["New Folder", "key:ctrl+shift+n", "⇧⌃N"], ["-"], ["Close Window", "close"]]],
            editMenu,
            ["View", [["as Icons", "key:ctrl+1", "⌃1"], ["as List", "key:ctrl+2", "⌃2"], ["as Columns", "key:ctrl+3", "⌃3"], ["as Gallery", "key:ctrl+4", "⌃4"], ["-"], ["Enter Full Screen", "fullscreen"], ["Mission Control", "overview"]]],
            ["Go", [["Home", "go:home"], ["Documents", "go:Documents"], ["Downloads", "go:Downloads"], ["Pictures", "go:Pictures"], ["Computer", "go:/"]]],
            windowMenu, helpMenu]
    }

    function openMenu(name) {
        // Menu-bar titles (scripted shots and agents): "logo", "app" or a title such as "Window".
        if (name === "logo") { logoMenu.toggle(); return }
        if (name === "app") { appNameMenu.toggle(); return }
        for (let i = 0; i < appMenuRep.count; i++) {
            const it = appMenuRep.itemAt(i)
            if (it && it.label === name) { it.toggle(); return }
        }
        const m = { wifi: wifiMenu, focus: focusMenu, battery: batteryMenu }[name]
        for (const x of [wifiMenu, focusMenu, batteryMenu]) if (x !== m) x.open = false
        if (m) { m.open = !m.open; if (m.open) m.opened() }
    }
    Connections {
        target: bar.shell
        function onMenuRequested(name) {
            const f = Hyprland.focusedMonitor
            if (!f || f.name === bar.screen.name) bar.openMenu(name)
        }
    }

    // Top bar surface material layer (Normal | Acrylic | Glass):
    // - Normal: opaque high-contrast Cutefish bar + 1 px bottom seam (no blur).
    // - Acrylic: frosted translucent band + subtle top wash + 1 px bottom seam.
    // - Glass: transparent Cutefish/macOS top bar with whisper legibility veil.
    Rectangle {
        anchors.fill: parent
        visible: bar.isNormal
        color: Theme.dark ? "#f5161920" : "#f6f2f4f8"
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            color: Theme.dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.10)
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: bar.isAcrylic
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.dark ? Qt.rgba(0.10, 0.11, 0.145, 0.78) : Qt.rgba(0.95, 0.96, 0.985, 0.80) }
            GradientStop { position: 1.0; color: Theme.dark ? Qt.rgba(0.08, 0.09, 0.12, 0.72) : Qt.rgba(0.93, 0.945, 0.975, 0.74) }
        }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            color: Theme.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.10)
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: bar.isGlass
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, Theme.increasedContrast ? 0.30 : 0.08) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.0) }
        }
    }

    // Decoration layer for the top bar (agent or Settings skins).
    DecorLayer { surface: "topBar" }

    // Legible drop shadow for Glass mode so white glyphs pop even over bright 4K skies.
    component Shadowed: MultiEffect {
        shadowEnabled: bar.isGlass
        shadowColor: Qt.rgba(0, 0, 0, Theme.increasedContrast ? 0.72 : 0.56)
        shadowBlur: 0.55
        shadowVerticalOffset: 1
    }

    Row {
        id: left
        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 2
        layer.enabled: bar.isGlass
        layer.effect: Shadowed {}
        MenuTitle { id: logoMenu; icon: "nexiloop"; items: [["About nexiloopOS", "about"], ["System Settings…", "settings"], ["-"], ["Mission Control", "overview"], ["Appearance: Glass / Acrylic / Normal…", "settings"], ["-"], ["Lock Screen", "lock", "⌘L"], ["Log Out…", "logout"], ["Restart…", "restart"], ["Shut Down…", "shutdown"]]; shell: bar.shell }
        MenuTitle { id: appNameMenu; label: bar.appName; bold: true; items: [["About " + bar.appName, "about"], ["-"], ["Hide " + bar.appName, "hide"], ["Quit " + bar.appName, "close", "⌘Q"]]; shell: bar.shell }
        Repeater {
            id: appMenuRep
            model: bar.appMenus
            MenuTitle {
                required property var modelData
                label: modelData[0]; items: modelData[1]; shell: bar.shell
                // Titles that would sit under the Spotlight capsule (600 px,
                // centred) step aside while it is open, as macOS does at the notch.
                readonly property bool underCapsule: bar.shell && bar.shell.spotlightOpen
                    && left.x + x + width > (bar.width - 600) / 2 - 6
                opacity: underCapsule ? 0 : 1
                Behavior on opacity { NumberAnimation { duration: Theme.ms(160) } }
            }
        }
    }

    Row {
        id: right
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 4
        layer.enabled: bar.isGlass
        layer.effect: Shadowed {}

        // Cutefish-inspired active AI agent control Stop pill (visible when an
        // authorised agent is controlling the desktop so the user can halt it).
        Rectangle {
            visible: bar.shell && bar.shell.agentActive
            width: visible ? agentStopRow.implicitWidth + 14 : 0
            height: bar.pillH - 2
            anchors.verticalCenter: parent.verticalCenter
            radius: height / 2
            color: agentStopHov.hovered ? Qt.rgba(0.98, 0.58, 0.08, 0.92) : Qt.rgba(0.95, 0.52, 0.06, 0.80)
            border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.28)
            Row {
                id: agentStopRow
                anchors.centerIn: parent; spacing: 5
                Rectangle { width: 6; height: 6; radius: 3; color: "white"; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    text: "Stop Agent"
                    color: "white"; font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                }
            }
            HoverHandler { id: agentStopHov }
            TapHandler { onTapped: if (bar.shell) bar.shell.stopAgentControl() }
        }

        // Cutefish-inspired active Screen Recording Stop pill.
        Rectangle {
            visible: bar.shell && bar.shell.recording
            width: visible ? recStopRow.implicitWidth + 14 : 0
            height: bar.pillH - 2
            anchors.verticalCenter: parent.verticalCenter
            radius: height / 2
            color: recStopHov.hovered ? Qt.rgba(1.0, 0.27, 0.23, 0.95) : Qt.rgba(0.92, 0.22, 0.18, 0.84)
            border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.24)
            Row {
                id: recStopRow
                anchors.centerIn: parent; spacing: 5
                Rectangle { width: 6; height: 6; radius: 3; color: "white"; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    text: "Stop"
                    color: "white"; font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                }
            }
            HoverHandler { id: recStopHov }
            TapHandler { onTapped: if (bar.shell) bar.shell.toggleRecording() }
        }

        Repeater {
            model: Theme.isHidden("topBar", "tray") ? [] : SystemTray.items
            Item {
                required property SystemTrayItem modelData
                width: 28; height: bar.pillH
                anchors.verticalCenter: parent.verticalCenter
                Rectangle { anchors.fill: parent; radius: 7; color: trayHover.hovered ? bar.pillHover : "transparent" }
                IconImage { anchors.centerIn: parent; implicitSize: 16; source: modelData.icon }
                HoverHandler { id: trayHover }
                TapHandler { onTapped: modelData.activate() }
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: if (modelData.hasMenu) modelData.display(bar, x, bar.barH + 4) }
            }
        }

        // macOS 27 order: battery, Wi-Fi, Focus, (Spotlight), Control Center, clock.
        BatteryMenu { id: batteryMenu; visible: UPower.displayDevice.isLaptopBattery && !Theme.isHidden("topBar", "battery"); shell: bar.shell }
        WifiMenu { id: wifiMenu; visible: !Theme.isHidden("topBar", "wifi"); shell: bar.shell }
        FocusMenu { id: focusMenu; visible: !Theme.isHidden("topBar", "focus"); shell: bar.shell }

        // Spotlight search button (hidden by default, as on macOS 27; ⌘Space opens it).
        Item {
            visible: !Theme.isHidden("topBar", "search")
            width: 28; height: bar.pillH
            anchors.verticalCenter: parent.verticalCenter
            Rectangle {
                anchors.fill: parent; radius: 7
                color: bar.shell && bar.shell.spotlightOpen ? bar.pillActive : (searchHov.hovered ? bar.pillHover : "transparent")
            }
            Icon { anchors.centerIn: parent; name: "search"; size: 15; color: bar.barInk }
            HoverHandler { id: searchHov }
            TapHandler { onTapped: bar.shell.spotlight("") }
        }

        // Control Center toggle (Cutefish active checked capsule state).
        Item {
            width: 30; height: bar.pillH
            anchors.verticalCenter: parent.verticalCenter
            Rectangle {
                anchors.fill: parent; radius: 7
                color: bar.shell && bar.shell.controlOpen ? bar.pillActive : (ccHov.hovered ? bar.pillHover : "transparent")
            }
            Icon { anchors.centerIn: parent; name: "toggles"; size: 15; color: bar.barInk }
            HoverHandler { id: ccHov }
            TapHandler { onTapped: bar.shell.control() }
        }

        // Date & Time -> Notification Center (respects 24h / date / seconds settings).
        Item {
            width: clockText.implicitWidth + 16; height: bar.pillH
            anchors.verticalCenter: parent.verticalCenter
            Rectangle {
                anchors.fill: parent; radius: 7
                color: bar.shell && bar.shell.centerOpen ? bar.pillActive : (clockHov.hovered ? bar.pillHover : "transparent")
            }
            Text {
                id: clockText
                anchors.centerIn: parent
                color: bar.barInk
                font.family: Theme.font
                font.pixelSize: bar.isCompact ? 12 : 13
                font.weight: Theme.wTitle
                readonly property string timeFmt: Theme.clock24h
                    ? (Theme.showSeconds ? "HH:mm:ss" : "HH:mm")
                    : (Theme.showSeconds ? "h:mm:ss AP" : "h:mm AP")
                text: Qt.formatDateTime(clock.date, Theme.showDate ? ("ddd d MMM " + timeFmt) : timeFmt)
                SystemClock { id: clock; precision: Theme.showSeconds ? SystemClock.Seconds : SystemClock.Minutes }
            }
            HoverHandler { id: clockHov }
            TapHandler { onTapped: bar.shell.notificationCenter() }
        }
    }
}
